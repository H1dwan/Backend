#include "HttpConnection.h"
#include "LogicSystem.h"

HttpConnection::HttpConnection(boost::asio::io_context& ioc) : _socket(ioc)
{
}

void HttpConnection::Start()
{
	auto self = shared_from_this();
	// 从_socket中异步读数据到_buffer和_request中
	http::async_read(_socket, _buffer, _request, [self](beast::error_code ec, std::size_t bytes_transferred) {
		try {
			if (ec) {
				std::cout << "http read error is " << ec.what() << std::endl;
				return;
			}
			// 忽略未使用的参数，避免编译器警告
			boost::ignore_unused(bytes_transferred);
			// 处理请求
			self->HandleReq();
			// 检查超时情况
			self->CheckDeadline();
		}
		catch (std::exception& exp) {
			std::cout << "HttpConnection exception is " << exp.what() << std::endl;
		}
	});
}

tcp::socket& HttpConnection::GetSocket()
{
	return _socket;
}

// 检测和处理超时情况
void HttpConnection::CheckDeadline()
{
	auto self = shared_from_this();
	deadline_.async_wait([self](beast::error_code ec) {
		if (!ec) {
			// 没有错误发生则断开连接
			self->_socket.close();
		}
	});
}


unsigned char ToHex(unsigned char x)
{
	return  x > 9 ? x + 55 : x + 48;
}

std::string _UrlEncode(const std::string& str) 
{
	std::string encoded_str;
	for (auto c : str) 
	{
		if (isalnum((unsigned char)c) ||
			(c == '-') ||
			(c == '_') ||
			(c == '.') ||
			(c == '~'))
			encoded_str += c;
		else if (c == ' ')	//为空字符
			encoded_str += "+";
		else
		{
			encoded_str += '%';
			encoded_str += ToHex((unsigned char)c >> 4);
			encoded_str += ToHex((unsigned char)c & 0x0F);
		}
	}
	return encoded_str;
}

unsigned char FromHex(unsigned char x)
{
	unsigned char y;
	if (x >= 'A' && x <= 'Z') y = x - 'A' + 10;
	else if (x >= 'a' && x <= 'z') y = x - 'a' + 10;
	else if (x >= '0' && x <= '9') y = x - '0';
	else assert(0);
	return y;
}

std::string _UrlDecode(const std::string& str)
{
	std::string decoded_str;
	for (size_t i = 0; i < str.size(); ++i)
	{
		if (str[i] == '+') decoded_str += ' ';
		else if (str[i] == '%')
		{
			assert(i + 2 < str.size());
			unsigned char high = FromHex((unsigned char)str[++i]);
			unsigned char low = FromHex((unsigned char)str[++i]);
			decoded_str += high * 16 + low;
		}
		else decoded_str += str[i];
	}
	return decoded_str;
}

// TODO: 验证正确性(对汉字的编码解码有问题)
void HttpConnection::PreParseGetParam()
{
	// 提取url get_test?key1=value1&key2=value2
	auto url = _request.target();
	size_t pos = url.find('?');
	// url请求不带参数
	if (pos == std::string::npos)
	{
		_get_url = url;
		return;
	}
	// 提取GET请求的url
	_get_url = url.substr(0, pos);
	// 提取携带参数的query
	while (pos != std::string::npos)
	{
		// 跳过‘?’或'&'
		pos += 1;
		// 寻找参数对的分隔符
		size_t next_pos = url.find('&', pos);
		// 此时只剩最后一组参数对
		if (next_pos == std::string::npos)
		{
			size_t eq_pos = url.find('=', pos);
			if (eq_pos != std::string::npos)
			{
				std::string key = _UrlDecode(url.substr(pos, eq_pos-pos));
				std::string value = _UrlDecode(url.substr(eq_pos + 1));
				//_get_params.insert_or_assign(std::move(key), std::move(value));
				_get_params[key] = value;
			}
			break;
		}
		// 截取参数对部分
		auto pair = url.substr(pos, next_pos - pos);
		size_t eq_pos = pair.find('=');
		if (eq_pos != std::string::npos)
		{
			std::string key = _UrlDecode(pair.substr(0, eq_pos));
			std::string value = _UrlDecode(pair.substr(eq_pos + 1));
			_get_params[key] = value;
			// C++17 的高效写法（由于用的GRPC太老，该项目使用C++14）
			//_get_params.insert_or_assign(std::move(key), std::move(value));
		}
		pos = next_pos;
	}
}

// 处理HTTP请求（解析请求）并生成响应
void HttpConnection::HandleReq()
{
	// 设置response版本
	_response.version(_request.version());
	// 设置为短连接
	_response.keep_alive(false);

	// 处理GET请求
	if (_request.method() == http::verb::get) {
		// 解析GET请求
		PreParseGetParam();
		// 调用LogicSystem进行对应的处理
		bool success = LogicSystem::GetInstance()->HandleGet(_get_url, shared_from_this());
		// 处理请求失败
		if (!success) {
			_response.result(http::status::not_found);
			_response.set(http::field::content_type, "text/plain");
			beast::ostream(_response.body()) << "url not found\r\n";
			WriteResponse();
			return;
		}
		// 设置response的状态码
		_response.result(http::status::ok);
		// 设置response中header的Server字段
		_response.set(http::field::server, "GateServer");
		WriteResponse();
		return;
	}

	// 处理POST请求
	if (_request.method() == http::verb::post) {
		// 调用LogicSystem进行对应的处理
		bool success = LogicSystem::GetInstance()->HandlePost(_request.target(), shared_from_this());
		// 处理请求失败
		if (!success) {
			_response.result(http::status::not_found);
			_response.set(http::field::content_type, "text/plain");
			beast::ostream(_response.body()) << "url not found\r\n";
			WriteResponse();
			return;
		}
		// 设置response的状态码
		_response.result(http::status::ok);
		// 设置response中header的Server字段
		_response.set(http::field::server, "GateServer");
		WriteResponse();
		return;
	}
}

// 将response异步写回到客户端
void HttpConnection::WriteResponse()
{
	auto self = shared_from_this();
	// 设置响应长度
	_response.content_length(_response.body().size());

	http::async_write(_socket, _response, [self](beast::error_code ec, std::size_t bytes_transferred) {
		// HTTP为短连接，发送完数据后不需要再监听对方连接
		// 关闭_socket的发送端（半关闭）
		self->_socket.shutdown(tcp::socket::shutdown_send, ec);
		// 取消定时器
		self->deadline_.cancel();
	});
}

