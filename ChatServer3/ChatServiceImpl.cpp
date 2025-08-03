#include "ChatServiceImpl.h"
#include "const.h"
#include "UserMgr.h"
#include "CSession.h"

ChatServiceImpl::ChatServiceImpl()
{
}

/// <summary>
/// 用于处理添加好友通知（待通知的对象位于本服务器上）
/// </summary>
/// <param name="context"></param>
/// <param name="request"></param>
/// <param name="response">传出参数</param>
/// <returns></returns>
Status ChatServiceImpl::NotifyAddFriend(ServerContext* context, const AddFriendReq* request, 
	AddFriendRsp* response)
{
	// 默认回复
	Defer defer([request, response]() {
		response->set_error(ErrorCodes::SUCCESS);
		response->set_applyuid(request->applyuid());
		response->set_touid(request->touid());
		});
	// 查找用户是否在本服务器（在或者离线，即上次在）
	auto session = UserMgr::GetInstance()->getSession(request->touid());
	// 用户不在内存中则，直接返回
	if (session == nullptr)	
	{
		//response->set_error(ErrorCodes::RPC_FAILED);
		return Status::OK;
	}
	// 在内存中，则直接发送通知对方
	Json::Value root;
	root["error"] = ErrorCodes::SUCCESS;
	root["applyuid"] = request->applyuid();
	root["name"] = request->name();
	root["desc"] = request->desc();
	root["icon"] = request->icon();
	root["gender"] = request->gender();
	root["nickname"] = request->nick();
	session->Send(root.toStyledString(), MSG_IDS::ID_NOTIFY_ADD_FRIEND_REQ);
	return Status::OK;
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
