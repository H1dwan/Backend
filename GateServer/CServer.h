#pragma once

#include "const.h"


class CServer : public std::enable_shared_from_this<CServer>
{
public:
	CServer(boost::asio::io_context& ioc, unsigned short port);
	// 监听并接受新连接
	void Start();

private:
	tcp::acceptor _acceptor;	// 监听新连接
	net::io_context& _ioc;		// 用于事件循环的上下文(引用类型，初始化必须使用初始化列表)
};

