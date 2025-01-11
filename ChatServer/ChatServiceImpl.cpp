#include "ChatServiceImpl.h"

ChatServiceImpl::ChatServiceImpl()
{
}

Status ChatServiceImpl::NotifyAddFriend(ServerContext* context, const AddFriendReq* request, 
	AddFriendRsp* response)
{
	return Status();
}

Status ChatServiceImpl::NotifyAuthFriend(ServerContext* context, const AuthFriendReq* request, 
	AuthFriendRsp* response)
{
	return Status();
}

Status ChatServiceImpl::NotifyTextChatMsg(ServerContext* context, const TextChatMsgReq* request, 
	TextChatMsgRsp* response)
{
	return Status();
}

bool ChatServiceImpl::getBaseInfo(std::string base_key, int uid, std::shared_ptr<UserInfo>& user_info)
{
	return false;
}
