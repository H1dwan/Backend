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
/// <param name="server_ip"></param>
/// <param name="req"></param>
/// <returns></returns>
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

AuthFriendRsp ChatGrpcClient::NotifyAuthFriend(std::string server_ip, const AuthFriendReq& req)
{
	return AuthFriendRsp();
}

TextChatMsgRsp ChatGrpcClient::NotifyTextChatMsg(std::string server_ip, const TextChatMsgReq& req, 
	Json::Value& rt_value)
{
	return TextChatMsgRsp();
}

bool ChatGrpcClient::getBaseInfo(std::string base_key, int uid, std::shared_ptr<UserInfo>& user_info)
{
	return false;
}
