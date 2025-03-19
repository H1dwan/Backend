#pragma once

#include "const.h"

/// <summary>
/// HTTP连接处理类，包含了处理请求、解析参数、管理连接状态和超时等功能（利用了beast库）
/// </summary>
class HttpConnection : public std::enable_shared_from_this<HttpConnection>
{
	friend class LogicSystem;

public:
	HttpConnection(boost::asio::io_context&);
	// 处理HTTP请求（异步读取数据）并管理连接状态
	void Start();
	tcp::socket& GetSocket();

private:
	// 检测超时
	void CheckDeadline();
	// 解析带参数的GET请求URL
	void PreParseGetParam();
	// 处理HTTP请求（解析请求）并生成响应
	void HandleReq();
	// 将response异步写回到客户端
	void WriteResponse();

private:
	// 该Http连接对应的socket
	tcp::socket _socket;
	// 读缓冲区
	beast::flat_buffer _buffer{ 8192 };
	// request消息
	http::request<http::dynamic_body> _request;
	// response消息
	http::response<http::dynamic_body> _response;
	// 超时断连计时器(从被创建起就开始计时)
	net::steady_timer deadline_{ _socket.get_executor(), std::chrono::seconds(60) };
	// GET请求的url
	std::string _get_url;
	// 带参GET请求的参数（键值对形式）
	std::unordered_map<std::string, std::string> _get_params;
};

