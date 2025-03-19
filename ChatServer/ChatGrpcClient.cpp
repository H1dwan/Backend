#include "ChatGrpcClient.h"
#include "ConfigMgr.h"
#include "utils.h"

ChatGrpcClient::ChatGrpcClient()
{
	auto& cfg = ConfigMgr::Inst();
	auto server_list = cfg["PeerServer"]["SERVERS"];
	auto server_names = utils::splitStrByDelimiter(server_list);

	for (const auto& server : server_names)
	{
		_pools[cfg[server]["NAME"]] = std::make_unique<GrpcConnPool<ChatService>>(5,
			cfg[server]["HOST"], cfg[server]["PORT"]);
	}
}

ChatGrpcClient::~ChatGrpcClient()
{
}

/// <summary>
/// 向指定的服务器发送添加好友的请求，并处理响应
/// </summary>
AddFriendRsp ChatGrpcClient::NotifyAddFriend(std::string server_ip, const AddFriendReq& req)
{
	AddFriendRsp rsp;
	// 定义默认响应
	Defer defer([&req, &rsp]() {
		rsp.set_error(ErrorCodes::SUCCESS);
		rsp.set_applyuid(req.applyuid());
		rsp.set_touid(req.touid());
		});
	// 从池子中取出对应服务器的连接
	auto find_iter = _pools.find(server_ip);
	if (find_iter == _pools.end())
	{
		rsp.set_error(ErrorCodes::RPC_FAILED);
		return rsp;
	}
	auto& pool = find_iter->second;
	ClientContext context;
	auto stub = pool->getConnection();
	Status status = stub->NotifyAddFriend(&context, req, &rsp);	// 发送请求
	// 自动回收连接
	Defer defer_conn([&stub, &pool, this]() {
		pool->returnConnection(std::move(stub));
		});
	// 处理响应结果
	if (!status.ok())
	{
		rsp.set_error(ErrorCodes::RPC_FAILED);
		return rsp;
	}
	return rsp;
}

/// <summary>
/// 向指定的服务器发送验证好友的请求，并处理响应
/// </summary>
AuthFriendRsp ChatGrpcClient::NotifyAuthFriend(std::string server_ip, const AuthFriendReq& req)
{
	AuthFriendRsp rsp;
	// 定义默认响应
	Defer defer([&req, &rsp]() {
		rsp.set_error(ErrorCodes::SUCCESS);
		rsp.set_fromuid(req.fromuid());
		rsp.set_touid(req.touid());
		});
	// 从池子中取出对应服务器的连接
	auto find_iter = _pools.find(server_ip);
	if (find_iter == _pools.end())
	{
		rsp.set_error(ErrorCodes::RPC_FAILED);
		return rsp;
	}
	auto& pool = find_iter->second;
	ClientContext context;
	auto stub = pool->getConnection();
	Status status = stub->NotifyAuthFriend(&context, req, &rsp);	// 发送请求
	// 自动回收连接
	Defer defer_conn([&stub, &pool, this]() {
		pool->returnConnection(std::move(stub));
		});
	// 处理响应结果
	if (!status.ok())
	{
		rsp.set_error(ErrorCodes::RPC_FAILED);
		return rsp;
	}
	return rsp;
}

TextChatMsgRsp ChatGrpcClient::NotifyTextChatMsg(std::string server_ip, const TextChatMsgReq& req, 
	Json::Value& rt_value)
{
	TextChatMsgRsp rsp;
	rsp.set_error(ErrorCodes::SUCCESS);
	// 定义默认响应
	Defer defer([&req, &rsp]() {
		rsp.set_fromuid(req.fromuid());
		rsp.set_touid(req.touid());
		for (const auto& text_data : req.textmsgs())
		{
			auto* new_msg = rsp.add_textmsgs();
			new_msg->set_msgid(text_data.msgid());
			new_msg->set_msgcontent(text_data.msgcontent());
		}
		});

	// 从池子中取出对应服务器的连接
	auto find_iter = _pools.find(server_ip);
	if (find_iter == _pools.end())
	{
		rsp.set_error(ErrorCodes::RPC_FAILED);
		return rsp;
	}
	auto& pool = find_iter->second;
	ClientContext context;
	auto stub = pool->getConnection();
	Status status = stub->NotifyTextChatMsg(&context, req, &rsp);	// 发送请求
	// 自动回收连接
	Defer defer_conn([&stub, &pool, this]() {
		pool->returnConnection(std::move(stub));
		});
	// 处理响应结果
	if (!status.ok())
	{
		rsp.set_error(ErrorCodes::RPC_FAILED);
		return rsp;
	}
	return rsp;
}

bool ChatGrpcClient::getBaseInfo(std::string base_key, int uid, std::shared_ptr<UserInfo>& user_info)
{
	return false;
}
