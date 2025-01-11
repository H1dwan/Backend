/*****************************************************************//**
 * \file   StatusServiceImpl.h
 * \brief  
 * 
 * \author 11361
 * \date   December 2024
 *********************************************************************/
#pragma once
#include <grpcpp/grpcpp.h>
#include "message.grpc.pb.h"

using grpc::Server;
using grpc::ServerBuilder;
using grpc::ServerContext;
using grpc::Status;

using message::StatusService;
using message::GetChatServerReq;
using message::GetChatServerRsp;
using message::LoginReq;
using message::LoginRsp;


// 聊天服务器的主机、端口、名称和连接计数
struct ChatServer
{
	std::string host;	
	std::string port;
	std::string name;	// ChatServer的名称
	int conn_cnt;
	
	// 默认构造函数
	ChatServer() : host(""), port(""), name(""), conn_cnt(0) {}
	// 有参构造函数
	explicit ChatServer(int cnt) : host(""), port(""), name(""), conn_cnt(cnt) {}
	ChatServer(const std::string& h, const std::string& p, const std::string& n) 
		: host(h), port(p), name(n), conn_cnt(0) {}
	// 拷贝构造函数
	ChatServer(const ChatServer& cs) : host(cs.host), port(cs.port), 
		name(cs.name), conn_cnt(cs.conn_cnt) {}
	// 拷贝赋值函数
	ChatServer& operator=(const ChatServer& cs)
	{
		if (this == &cs)
		{
			return *this;
		}
		this->host = cs.host;
		this->port = cs.port;
		this->name = cs.name;
		this->conn_cnt = cs.conn_cnt;
		return *this;
	}
};


class StatusServiceImpl final : public StatusService::Service
{
public:
	StatusServiceImpl();
	Status GetChatServer(ServerContext* contex, const GetChatServerReq* request,
		GetChatServerRsp* reply) override;
	Status Login(ServerContext* contex, const LoginReq* request,
		LoginRsp* reply) override;

private:
	void insertToken(int uid, std::string token);
	ChatServer getChatServer();

private:
	// key: ChatServer的名字, val: 是ChatServer数据结构(内含其 IP 端口号 连接数)
	std::unordered_map<std::string, ChatServer> _servers;	// config 文件中读取到的 ChatServers
	std::mutex _server_mtx;
};

