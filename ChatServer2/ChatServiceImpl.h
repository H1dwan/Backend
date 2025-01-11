/*****************************************************************//**
 * \file   ChatServiceImpl.h
 * \brief  
 * 
 * \author 11361
 * \date   January 2025
 *********************************************************************/
#pragma once
#include "message.grpc.pb.h"
#include "data.h"

using grpc::Status;
using grpc::ServerContext;

using message::ChatService;

using message::AddFriendReq;
using message::AddFriendRsp;

using message::AuthFriendReq;
using message::AuthFriendRsp;

using message::TextChatMsgReq;
using message::TextChatMsgRsp;

class ChatServiceImpl final : public ChatService::Service
{
public:
	ChatServiceImpl();

	Status NotifyAddFriend(ServerContext* context, const AddFriendReq* request, 
		AddFriendRsp* response) override;

	Status NotifyAuthFriend(ServerContext* context, const AuthFriendReq* request, 
		AuthFriendRsp* response) override;

	Status NotifyTextChatMsg(ServerContext* context, const TextChatMsgReq* request, 
		TextChatMsgRsp* response)override;

	bool getBaseInfo(std::string base_key, int uid, std::shared_ptr<UserInfo>& user_info);
};

