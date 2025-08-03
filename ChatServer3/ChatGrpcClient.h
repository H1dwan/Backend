/*****************************************************************//**
 * \file   ChatGrpcClient.h
 * \brief  
 * 
 * \author 11361
 * \date   January 2025
 *********************************************************************/
#pragma once
#include <unordered_map>
#include "message.grpc.pb.h"
#include "Singleton.hpp"
#include "GrpcConnPool.hpp"
#include "data.h"

using grpc::Status;
using grpc::ClientContext;

using message::ChatService;

using message::AddFriendReq;
using message::AddFriendRsp;

using message::AuthFriendReq;
using message::AuthFriendRsp;

using message::TextChatMsgReq;
using message::TextChatMsgRsp;

class ChatGrpcClient : public Singleton<ChatGrpcClient>
{
	friend class Singleton<ChatGrpcClient>;
public:
	~ChatGrpcClient();

	AddFriendRsp NotifyAddFriend(std::string server_ip, const AddFriendReq& req);
	AuthFriendRsp NotifyAuthFriend(std::string server_ip, const AuthFriendReq& req);
	TextChatMsgRsp NotifyTextChatMsg(std::string server_ip, const TextChatMsgReq& req, Json::Value& rt_value);

	bool getBaseInfo(std::string base_key, int uid, std::shared_ptr<UserInfo>& user_info);

private:
	ChatGrpcClient();

private:
	// key: ChatServer的NAME, val: 对应的连接池，不同服务器的连接池
	std::unordered_map<std::string, std::unique_ptr<GrpcConnPool<ChatService>>> _pools;
};

