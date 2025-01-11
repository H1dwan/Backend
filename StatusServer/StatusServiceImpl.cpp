#include "StatusServiceImpl.h"
#include <boost/uuid/uuid.hpp>            // uuid class
#include <boost/uuid/uuid_generators.hpp> // uuid generators
#include <boost/uuid/uuid_io.hpp> 
#include <sstream> 
#include "ConfigMgr.h"
#include "RedisMgr.h"
#include "utils.h"

std::string gen_unique_string();

StatusServiceImpl::StatusServiceImpl()
{
	auto& cfg = ConfigMgr::Inst();
	// 读取 ChatServers 聊天服务器列表（名称）
	auto server_list = utils::splitStrByDelimiter(cfg["ChatServers"]["NAME"]);
	for (const auto& server_name : server_list)
	{
		auto server = ChatServer({ cfg[server_name]["HOST"],
			cfg[server_name]["PORT"], server_name });
		// 打印
		std::cout << "--------------------------\n";
		std::cout << server_name << ":\n";
		std::cout << "HOST: " << server.host << ":\n";
		std::cout << "PORT: " << server.port << ":\n";
		this->_servers.insert({ server_name, server });
	}
	std::cout << "--------------------------\n";
}


// 用于处理获取聊天服务器请求并返回相应的服务器信息
Status StatusServiceImpl::GetChatServer(ServerContext* contex,
	const GetChatServerReq* request, GetChatServerRsp* reply)
{
	std::string prefix("local StatusServer has received :  ");
	const auto& server = this->getChatServer();

	reply->set_error(ErrorCodes::SUCCESS);
	reply->set_port(server.port);
	reply->set_host(server.host);
	reply->set_token(gen_unique_string());
	// 将 token 和 uid 存入 Redis 中
	this->insertToken(request->uid(), reply->token());
	return Status::OK;
}

// 处理 ChatServer 发来的登录验证
Status StatusServiceImpl::Login(ServerContext* contex, const LoginReq* request, LoginRsp* reply)
{
	auto uid = request->uid();
	auto token = request->token();

	std::string token_key = USER_TOKEN_PREFIX + std::to_string(uid);
	std::string token_val;	// 传出参数
	if (!RedisMgr::GetInstance()->Get(token_key, token_val))
	{
		reply->set_error(ErrorCodes::UID_INVALID);
		return Status::OK;
	}
	if (token_val != token)
	{
		reply->set_error(ErrorCodes::TOKEN_INVALID);
		return Status::OK;
	}

	// 验证成功
	reply->set_error(ErrorCodes::SUCCESS);
	reply->set_uid(uid);
	reply->set_token(token);
	return Status::OK;
}


// 将用户 uid 和其对应的 token 存入 Redis 中
void StatusServiceImpl::insertToken(int uid, std::string token)
{
	std::string token_key = USER_TOKEN_PREFIX + std::to_string(uid);
	RedisMgr::GetInstance()->Set(token_key, token);
}


// 采用轮询的方式, 分配一个连接数最少的 ChatServer (简易的负载均衡策略)
ChatServer StatusServiceImpl::getChatServer()
{
	// TODO: 跟项目源码不一样，需要测试
	std::lock_guard<std::mutex> lock(this->_server_mtx);
	ChatServer minServer(INT_MAX);

	// 轮询遍历所有的 ChatServer
	for (auto& server : this->_servers)
	{
		auto cnt_str = RedisMgr::GetInstance()->HGet(LOGIN_COUNT, server.first);
		// 将读到的字符串类型的连接数转换为 int 类型
		server.second.conn_cnt = cnt_str.empty() ? INT_MAX : std::stoi(cnt_str);
		
		if (server.second.conn_cnt <= minServer.conn_cnt)
		{
			minServer = server.second;
		}
	}
	return minServer;
}


static std::string gen_unique_string() {
	// 创建UUID对象
	boost::uuids::uuid uuid = boost::uuids::random_generator()();

	// 使用 stringstream 将UUID转换为字符串
	std::stringstream ss;
	ss << uuid;
	std::string unique_string = ss.str();

	return unique_string;
}
