#include "ChatServiceImpl.h"
#include "const.h"
#include "UserMgr.h"
#include "RedisMgr.h"
#include "MysqlMgr.h"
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
	// 默认回复
	Defer defer([request, response]() {
		response->set_error(ErrorCodes::SUCCESS);
		response->set_fromuid(request->fromuid());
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
	root["fromuid"] = request->fromuid();
	root["touid"] = request->touid();

	auto user_info = std::make_shared<UserInfo>();
	if (!getBaseInfo(USER_BASE_INFO + std::to_string(request->fromuid()), request->fromuid(), user_info))
	{
		root["error"] = ErrorCodes::UID_INVALID;
	}
	else 
	{
		root["gender"] = user_info->gender;
		root["name"] = user_info->name;
		root["nickname"] = user_info->nickname;
		root["icon"] = user_info->icon;
	}

	session->Send(root.toStyledString(), MSG_IDS::ID_NOTIFY_AUTH_FRIEND_REQ);
	return Status::OK;
}

Status ChatServiceImpl::NotifyTextChatMsg(ServerContext* context, const TextChatMsgReq* request, 
	TextChatMsgRsp* response)
{
	// 查找用户是否在本服务器（在或者离线，即上次在）
	auto session = UserMgr::GetInstance()->getSession(request->touid());
	response->set_error(ErrorCodes::SUCCESS);
	response->set_fromuid(request->fromuid());
	response->set_touid(request->touid());
	// 用户不在内存中则，直接返回
	if (session == nullptr)
	{
		//response->set_error(ErrorCodes::RPC_FAILED);
		return Status::OK;
	}

	// 在内存中，则直接发送通知对方
	Json::Value root;
	root["error"] = ErrorCodes::SUCCESS;
	root["fromuid"] = request->fromuid();
	root["touid"] = request->touid();

	// 将聊天数据组织为数组
	Json::Value text_array;
	for (auto& msg : request->textmsgs()) {
		Json::Value element;
		element["content"] = msg.msgcontent();
		element["msgid"] = msg.msgid();
		text_array.append(element);
	}
	root["text_array"] = text_array;

	session->Send(root.toStyledString(), MSG_IDS::ID_NOTIFY_TEXT_CHAT_MSG_REQ);
	return Status::OK;
}

bool ChatServiceImpl::getBaseInfo(std::string base_key, int uid, std::shared_ptr<UserInfo>& user_info)
{
	// 优先从 redis 中查询用户信息(JSON格式的字符串)
	std::string info_str;
	if (RedisMgr::GetInstance()->Get(base_key, info_str))
	{
		Json::Value root;
		Json::Reader reader;
		reader.parse(info_str, root);
		user_info->uid = root["uid"].asInt();
		user_info->gender = root["gender"].asInt();
		user_info->name = root["name"].asString();
		user_info->nickname = root["nickname"].asString();
		user_info->passwd = root["passwd"].asString();
		user_info->email = root["email"].asString();
		user_info->desc = root["desc"].asString();
		user_info->icon = root["icon"].asString();
		std::cout << info_str << std::endl;
	}
	else	//redis 中没有则查询 mysql
	{
		std::shared_ptr<UserInfo> p_user_info = nullptr;
		p_user_info = MysqlMgr::GetInstance()->GetUser(uid);
		if (p_user_info == nullptr)
		{
			return false;
		}
		// 将数据传出
		user_info = p_user_info;
		// 将 mysql 中的内容写入 redis 缓存
		Json::Value redis_root;
		redis_root["uid"] = uid;
		redis_root["passwd"] = user_info->passwd;
		redis_root["name"] = user_info->name;
		redis_root["email"] = user_info->email;
		redis_root["nickname"] = user_info->nickname;
		redis_root["desc"] = user_info->desc;
		redis_root["gender"] = user_info->gender;
		redis_root["icon"] = user_info->icon;
		RedisMgr::GetInstance()->Set(base_key, redis_root.toStyledString());
	}
	return true;
}
