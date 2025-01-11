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

AddFriendRsp ChatGrpcClient::NotifyAddFriend(std::string server_ip, const AddFriendReq& req)
{
	return AddFriendRsp();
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
