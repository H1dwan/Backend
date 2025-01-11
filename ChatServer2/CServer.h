/*****************************************************************//**
 * \file   CServer.h
 * \brief  
 * 
 * \author 11361
 * \date   December 2024
 *********************************************************************/
#pragma once
#include <map>
#include <mutex>
#include <memory>
#include <boost/asio.hpp>
#include "CSession.h"

using boost::asio::ip::tcp;

class CSession;

class CServer
{
public:
	CServer(boost::asio::io_context& io_context, uint16_t port);
	~CServer();
	void ClearSession(std::string);

private:
	void StartAccept();
	void HandleAccept(std::shared_ptr<CSession>, const boost::system::error_code&);

private:
	uint16_t _port;
	boost::asio::io_context& _io_context;
	tcp::acceptor _acceptor;
	// 保存会话的 map，key是会话ID（在CSession中产生），val 是 session 实例
	std::map<std::string, std::shared_ptr<CSession>> _sessions;
	std::mutex _mutex;
};

