#include "CSession.h"
#include "CServer.h"
#include "LogicSystem.h"

CSession::CSession(boost::asio::io_context& io_context, CServer* server)
	: _socket(io_context), _server(server), _b_closed(false), _b_head_parsed(false), _user_uid(0)
{
	boost::uuids::uuid  rand_id = boost::uuids::random_generator()();
	_session_id = boost::uuids::to_string(rand_id);
	_recv_head_node = std::make_shared<MsgNode>(HEAD_TOTAL_LEN);
	::memset(_data, 0, MAX_LENGTH);
}

CSession::~CSession()
{
	std::cout << "~CSession destruct" << std::endl;
}

void CSession::Start()
{
	AsyncReadHead();
}

void CSession::Close()
{
	// 取消所有挂起的异步操作。
	_socket.cancel();
	_socket.close();
	_b_closed = true;
}

tcp::socket& CSession::GetSocket()
{
	return _socket;
}

const std::string& CSession::GetSessionID()
{
	return _session_id;
}

int CSession::GetUserUID() const
{
	return _user_uid;
}

std::shared_ptr<CSession> CSession::GetSharedSelf()
{
	return shared_from_this();
}

void CSession::SetUserUID(int uid)
{
	_user_uid = uid;
}


/**
 * 异步读取 TCP 会话的头部信息，如果头部信息读取成功且合法则继续异步读取消息体.
 * 
 */
void CSession::AsyncReadHead()
{
	auto self = shared_from_this();
	_AsyncReadAll(HEAD_TOTAL_LEN, [self](const boost::system::error_code& ec, size_t bytes_transferred) {
		try
		{
			if (ec)
			{
				std::cout << "handle read failed, error is " << ec.what() << std::endl;
				self->Close();	// 关闭该会话
				self->_server->ClearSession(self->_session_id);	// 通知服务器清除该会话
				return;
			}
			// 长度不匹配（不会发生）
			if (bytes_transferred < HEAD_TOTAL_LEN)
			{
				std::cout << "read length not match, read [" << bytes_transferred << "] , total ["
					<< HEAD_TOTAL_LEN << "]" << std::endl;
				self->Close();	// 关闭该会话
				self->_server->ClearSession(self->_session_id);	// 通知服务器清除该会话
				return;
			}

			// 解析 head 中的 msg_id 和 msg_len
			self->_recv_head_node->Clear();
			memcpy(self->_recv_head_node->_data, self->_data, bytes_transferred);
			// 提取 msg_id
			uint16_t msg_id = 0;
			memcpy(&msg_id, self->_recv_head_node->_data, HEAD_ID_LEN);
			msg_id = boost::asio::detail::socket_ops::network_to_host_short(msg_id);
			std::cout << "msg_id is " << msg_id << std::endl;
			// id非法
			if (msg_id > MAX_LENGTH) {
				std::cout << "invalid msg_id is " << msg_id << std::endl;
				self->Close();
				//_server->ClearSession(_session_id);
				return;
			}
			// 提取 msg_len
			uint16_t msg_len = 0;
			memcpy(&msg_len, self->_recv_head_node->_data + HEAD_ID_LEN, HEAD_DATA_LEN);
			msg_len = boost::asio::detail::socket_ops::network_to_host_short(msg_len);
			std::cout << "msg_len is " << msg_len << std::endl;
			// 长度非法
			if (msg_len > MAX_LENGTH) {
				std::cout << "invalid data length is " << msg_len << std::endl;
				self->_server->ClearSession(self->_session_id);
				return;
			}
			// 创建 RecvNode 并异步读取消息体
			self->_recv_msg_node = std::make_shared<RecvNode>(msg_len, msg_id);
			self->AsyncReadBody(msg_len);
		}
		catch (const std::exception& e)
		{
			std::cout << "Exception code is " << e.what() << std::endl;
		}	
	});
}


/**
 * 异步读取 TCP 会话的消息体信息，如果消息体读取成功则继续异步读取头部信息.
 * 
 * \param total_len	消息体的长度或字节数
 */
void CSession::AsyncReadBody(uint16_t total_len)
{
	auto self = shared_from_this();
	_AsyncReadAll(total_len, [self, total_len](const boost::system::error_code& ec, size_t bytes_transferred) {
		try
		{
			if (ec)
			{
				std::cout << "handle read failed, error is " << ec.what() << std::endl;
				self->Close();	// 关闭该会话
				//_server->ClearSession(_session_id);	// 通知服务器清除该会话
				return;
			}
			if (bytes_transferred < total_len)
			{
				std::cout << "read length not match, read [" << bytes_transferred << "] , total ["
					<< HEAD_TOTAL_LEN << "]" << std::endl;
				self->Close();	// 关闭该会话
				//_server->ClearSession(_session_id);	// 通知服务器清除该会话
				return;
			}
			// 读取消息体
			memcpy(self->_recv_msg_node->_data, self->_data, bytes_transferred);
			// 更新 RecvNode 中的当前数据长度
			self->_recv_msg_node->_cur_len += bytes_transferred;
			self->_recv_msg_node->_data[self->_recv_msg_node->_total_len] = '\0';
			// echo 回包
			self->Send(self->_recv_msg_node->_data, ID_TEST_SERVER);
			//std::cout << "receive data is " << self->_recv_msg_node->_data << std::endl;
			//// 将消息投递到逻辑队列中
			//LogicSystem::GetInstance()->PostMsgToQue(std::make_shared<LogicNode>(self->GetSharedSelf(),
			//	self->_recv_msg_node));
			// 继续监听头部接受事件
			self->AsyncReadHead();
		}
		catch (const std::exception& e)
		{
			std::cout << "Exception code is " << e.what() << std::endl;
		}
		});
}

void CSession::Send(std::string msg, uint16_t msg_id)
{
	Send(msg.c_str(), msg.length(), msg_id);
}


/**
 * 将消息加入发送队列并发送（由回调递归发送）.
 * 
 * \param msg		待发送的消息
 * \param max_len	消息长度
 * \param msg_id	消息的类型
 */
void CSession::Send(const char* msg, uint16_t max_len, uint16_t msg_id)
{
	std::lock_guard<std::mutex> lock(_send_lock);
	auto que_size = _send_que.size();
	if (que_size > MAX_SENDQUE)
	{
		std::cout << "session: " << _session_id << " send que fulled, size is " << MAX_SENDQUE << std::endl;
		return;
	}
	_send_que.push(std::make_shared<SendNode>(msg, max_len, msg_id));
	if (que_size > 0)
	{
		return;
	}
	// 发送队列当前为空，则直接发送
	auto& send_node = _send_que.front();	// 在回调中 pop 保证数据发送的完整性
	boost::asio::async_write(_socket, boost::asio::buffer(send_node->_data, send_node->_total_len),
		std::bind(&CSession::_HandleWrite, this, std::placeholders::_1, GetSharedSelf()));
}


// 异步读取 TCP 套接字中 max_len 个字节长度的数据
void CSession::_AsyncReadAll(size_t max_len, ReadCallbackHandler handler)
{
	::memset(_data, 0, MAX_LENGTH);
	_AsyncReadSome(0, max_len, handler);
}


/**
 * 异步读取 TCP 套接字中的指定字节数的数据.
 * 
 * \param read_len	已经读取的字节数
 * \param total_len	需要读取的总字节数
 * \param handler	每次读取完成后调用的回调函数（由上层指定处理方法并传入）
 */
void CSession::_AsyncReadSome(size_t read_len, size_t total_len, ReadCallbackHandler handler)
{
	// 确保在异步操作过程中对象不会被销毁
	auto self = shared_from_this();
	_socket.async_read_some(boost::asio::buffer(_data + read_len, total_len - read_len), 
		[read_len, total_len, handler, self](const boost::system::error_code& ec, size_t bytes_transferred) 
		{
			// 出现错误，调用回调函数
			if (ec)	
			{
				handler(ec, read_len + bytes_transferred);
				return;
			}
			// 读取已经完成，调用回调函数
			if (read_len + bytes_transferred >= total_len)
			{
				handler(ec, read_len + bytes_transferred);
				return;
			}
			// 没有错误，且长度不足，则递归调用继续读取剩余数据
			self->_AsyncReadSome(read_len + bytes_transferred, total_len, handler);
	});
}


/**
 * 处理异步写操作的结果。如果写操作成功，它会从发送队列中移除已发送的消息，并递归继续发送队列中的下一条消息.
 * 
 * \param ec
 * \param shared_self
 */
void CSession::_HandleWrite(const boost::system::error_code& ec, std::shared_ptr<CSession> shared_self)
{
	try
	{
		if (ec)
		{
			std::cout << "handle write failed, error is " << ec.what() << std::endl;
			Close();
			_server->ClearSession(_session_id);
			return;
		}
		
		std::lock_guard<std::mutex> lock(_send_lock);
		_send_que.pop();	// 执行回调表明数据已经成功发送，此时才能将数据 pop 
		// 发送队列不为空则递归继续发送
		if (!_send_que.empty())
		{
			auto send_node = _send_que.front();
			boost::asio::async_write(_socket, boost::asio::buffer(send_node->_data, send_node->_total_len),
				std::bind(&CSession::_HandleWrite, this, std::placeholders::_1, shared_self));
		}

	}
	catch (const std::exception& e)
	{
		std::cerr << "Exception code : " << e.what() << std::endl;
	}
}
