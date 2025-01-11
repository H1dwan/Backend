#include "CServer.h"
#include <iostream>
#include "AsioIOServicePool.h"
#include "UserMgr.h"


CServer::CServer(boost::asio::io_context& io_context, uint16_t port)
	: _io_context(io_context), _port(port), _acceptor(io_context, tcp::endpoint(tcp::v4(), port))
{
	std::cout << "ChatServer start success, listen on port: " << _port << std::endl;
	// 开始接受连接
	StartAccept();
}


CServer::~CServer()
{
	std::cout << "Server destruct listen on port : " << _port << std::endl;
}

void CServer::ClearSession(std::string session_id)
{
	if (_sessions.find(session_id) != _sessions.end())
	{
		// 移除用户 uid 和 session 的关联
		UserMgr::GetInstance()->rmvUserSession(_sessions[session_id]->GetUserUID());
	}
	{
		std::lock_guard<std::mutex> lock(_mutex);
		_sessions.erase(session_id);
	}
}

void CServer::StartAccept()
{
	// 从池中拿一个 io_context 供新的会话使用
	auto& io_context = AsioIOServicePool::GetInstance()->GetIOService();
	auto new_session = std::make_shared<CSession>(io_context, this);
	// 异步接受连接
	_acceptor.async_accept(new_session->GetSocket(),
		std::bind(&CServer::HandleAccept, this, new_session, std::placeholders::_1));
}

/**
 * 处理新连接的回调函数.
 * 
 * \param new_session
 * \param ec
 */
void CServer::HandleAccept(std::shared_ptr<CSession> new_session, const boost::system::error_code& ec)
{
	if (ec)
	{
		std::cout << "session accept failed, error is " << ec.what() << std::endl;
	}
	else 
	{
		new_session->Start();
		std::lock_guard<std::mutex> lock(_mutex);
		_sessions.insert({ new_session->GetSessionID(), new_session });
		std::cout << "accept a new session..." << std::endl;
	}
	StartAccept();
}
