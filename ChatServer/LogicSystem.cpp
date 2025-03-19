#include "LogicSystem.h"
#include <json/value.h>
#include <json/reader.h>
#include "const.h"
#include "RedisMgr.h"
#include "MysqlMgr.h"
#include "ConfigMgr.h"
#include "UserMgr.h"
#include "utils.h"
#include "ChatGrpcClient.h"

LogicSystem::LogicSystem() : _b_stop(false)
{
	_RegisterCallback();
	_worker_thread = std::thread(&LogicSystem::_DealMsg, this);
}

LogicSystem::~LogicSystem()
{
	_b_stop = true;
	_cond.notify_all();
	_worker_thread.join();
}

void LogicSystem::PostMsgToQue(std::shared_ptr<LogicNode> msg)
{
	std::unique_lock<std::mutex> lock(_mutex);
	_msg_que.push(msg);
	// 由0变为1则发送通知信号
	if (_msg_que.size() == 1)
	{
		lock.unlock();
		_cond.notify_one();
	}
}

/**
 * 在工作线程中无限循环地从消息队列中取出消息并调用相应的回调函数进行处理，直到 _b_stop 被设置为 true.
 * 
 */
void LogicSystem::_DealMsg()
{
	while (true)
	{
		std::unique_lock<std::mutex> lock(_mutex);

		// 队列为空且服务未停止，则用条件变量阻塞等待并释放锁
		while (_msg_que.empty() && !_b_stop)
		{
			_cond.wait(lock);
		}

		// 队列不为空但服务停止，则顺序执行所有待处理的消息，执行完后退出外层循环
		if (_b_stop)
		{
			while (!_msg_que.empty())
			{
				auto msg_node = _msg_que.front();
				auto msg_id = msg_node->_recv_node->GetMsgID();
				std::cout << "recv_msg id  is " << msg_id << std::endl;
				auto iter = _fun_callbacks.find(msg_id);
				if (iter == _fun_callbacks.end())
				{
					std::cout << "no matched callback function to handle " << msg_id << std::endl;
					_msg_que.pop();
					continue;
				}
				iter->second(msg_node->_session, msg_id,
					std::string(msg_node->_recv_node->_data, msg_node->_recv_node->_cur_len));
				_msg_que.pop();
			}
			break;
		}

		// 队列不为空且服务未停止，则顺序执行队列中的每个消息节点
		auto msg_node = _msg_que.front();
		auto msg_id = msg_node->_recv_node->GetMsgID();
		std::cout << "recv_msg id  is " << msg_id << std::endl;
		auto iter = _fun_callbacks.find(msg_id);
		if (iter == _fun_callbacks.end())
		{
			std::cout << "no matched callback function to handle " << msg_id << std::endl;
			_msg_que.pop();
			continue;
		}
		iter->second(msg_node->_session, msg_id,
			std::string(msg_node->_recv_node->_data, msg_node->_recv_node->_cur_len));
		_msg_que.pop();
	}
}

void LogicSystem::_RegisterCallback()
{
	_fun_callbacks[MSG_CHAT_LOGIN] = std::bind(&LogicSystem::_LoginHandler, this,
		std::placeholders::_1, std::placeholders::_2, std::placeholders::_3);

	_fun_callbacks[ID_SEARCH_USER_REQ] = std::bind(&LogicSystem::_SearchInfo, this,
		std::placeholders::_1, std::placeholders::_2, std::placeholders::_3);

	_fun_callbacks[ID_ADD_FRIEND_REQ] = std::bind(&LogicSystem::_AddFriendApply, this,
		std::placeholders::_1, std::placeholders::_2, std::placeholders::_3);

	_fun_callbacks[ID_AUTH_FRIEND_REQ] = std::bind(&LogicSystem::_AuthFriendApply, this,
		std::placeholders::_1, std::placeholders::_2, std::placeholders::_3);

	_fun_callbacks[ID_TEXT_CHAT_MSG_REQ] = std::bind(&LogicSystem::_DealChatTextMsg, this,
		std::placeholders::_1, std::placeholders::_2, std::placeholders::_3);
}

/// <summary>
/// 处理客户端的登录请求
/// </summary>
void LogicSystem::_LoginHandler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data)
{
	// 将字节消息解析为 JSON 格式
	Json::Value src_root;
	Json::Reader reader;
	reader.parse(msg_data, src_root);
	auto uid = src_root["uid"].asInt();
	auto token = src_root["token"].asString();
	std::cout << "user login uid is  " << uid << " user token  is " << token << std::endl;

	Json::Value root;	// 返回给客户端的消息
	// 使用 defer 来实现离开作用域后自动发送
	Defer defer([this, &root, session]() {
		std::string return_str = root.toStyledString();
		session->Send(return_str, MSG_IDS::MSG_CHAT_LOGIN_RSP);
		});

	// 从 redis 获取用户 token 进行验证
	std::string token_key = USER_TOKEN_PREFIX + std::to_string(uid);
	std::string token_value;
	if (!RedisMgr::GetInstance()->Get(token_key, token_value))
	{
		root["error"] = ErrorCodes::TOKEN_INVALID;
		return;
	}
	if (token != token_value)
	{
		root["error"] = ErrorCodes::TOKEN_INVALID;
		return;
	}
	
	// uid 验证
	std::string base_key = USER_BASE_INFO + std::to_string(uid);
	auto user_info = std::make_shared<UserInfo>();
	// TODO: 改写 GetBaseInfo 实现统一 GetUserByUID
	if (!_GetBaseInfo(base_key, uid, user_info))
	{
		root["error"] = ErrorCodes::UID_INVALID;
		return;
	}
	// 验证成功
	root["error"] = ErrorCodes::SUCCESS;
	root["uid"] = uid;
	root["gender"] = user_info->gender;
	root["name"] = user_info->name;
	root["email"] = user_info->email;
	root["passwd"] = user_info->passwd;
	root["nickname"] = user_info->nickname;
	root["desc"] = user_info->desc;
	root["icon"] = user_info->icon;

	// 从 mysql 数据库获取申请列表
	std::vector<std::shared_ptr<ApplyInfo>> apply_list;
	if (_GetFriendApplyInfo(uid, apply_list))
	{
		for (auto& apply : apply_list)
		{
			Json::Value apply_notice;
			apply_notice["name"] = apply->name;
			apply_notice["uid"] = apply->uid;
			apply_notice["icon"] = apply->icon;
			apply_notice["nickname"] = apply->nickname;
			apply_notice["gender"] = apply->gender;
			apply_notice["desc"] = apply->desc;
			apply_notice["status"] = apply->status;
			root["apply_list"].append(apply_notice);
		}
	}

	// 获取好友列表
	std::vector<std::shared_ptr<UserInfo>> friend_list;
	if (_GetFriendList(uid, friend_list))
	{
		for (const auto& friend_ele : friend_list)
		{
			Json::Value obj;
			obj["name"] = friend_ele->name;
			obj["uid"] = friend_ele->uid;
			obj["icon"] = friend_ele->icon;
			obj["nickname"] = friend_ele->nickname;
			obj["gender"] = friend_ele->gender;
			obj["desc"] = friend_ele->desc;
			obj["backname"] = friend_ele->back;
			root["friend_list"].append(obj);
		}
	}

	// 更新 Redis 中 ChatServer 的登录数量
	std::string server_name = ConfigMgr::Inst()["SelfServer"]["NAME"];
	auto rd_res = RedisMgr::GetInstance()->HGet(LOGIN_COUNT, server_name);	// 从 Redis 读取登录数
	int count = rd_res.empty() ? 1 : std::stoi(rd_res) + 1;
	RedisMgr::GetInstance()->HSet(LOGIN_COUNT, server_name, std::to_string(count));	// 更新登录数

	// 将 Session 和 用户UID绑定
	session->SetUserUID(uid);
	// 为用户设置登录ip server的名字（利用uid找到用户所在服务器）
	std::string ipkey = USER_IP_PREFIX + std::to_string(uid);
	RedisMgr::GetInstance()->Set(ipkey, server_name);
	// uid和session绑定管理, 方便以后踢人操作
	UserMgr::GetInstance()->setUserSession(uid, session);
}

/// <summary>
/// 处理搜索用户请求
/// </summary>
/// <param name="session"></param>
/// <param name="msg_id"></param>
/// <param name="msg_data"></param>
void LogicSystem::_SearchInfo(std::shared_ptr<CSession> session, const short& msg_id, const std::string& msg_data)
{
	// 将字节消息解析为 JSON 格式
	Json::Value src_root;
	Json::Reader reader;
	reader.parse(msg_data, src_root);
	auto uid_str = src_root["uid"].asString();	// 可能是UID或者用户名name
	std::cout << "user SearchInfo uid is  " << uid_str << std::endl;

	Json::Value root;	// 返回给客户端的消息
	// 使用 defer 来实现离开作用域后自动发送
	Defer defer([this, &root, session]() {
		std::string return_str = root.toStyledString();
		session->Send(return_str, MSG_IDS::ID_SEARCH_USER_RSP);
		});

	// 将 uid_str 转换成 uid 进行查询
	auto uid = utils::isDigits(uid_str) ? std::stoi(uid_str)
		: MysqlMgr::GetInstance()->GetUIDByName(uid_str);
	_GetUserByUID(uid, root);
	return;
}

/// <summary>
/// 处理客户端发来的添加好友请求 ID_ADD_FRIEND_REQ
/// 根据好友所处服务器，对该请求进行转发，
/// </summary>
void LogicSystem::_AddFriendApply(std::shared_ptr<CSession> session, const short& msg_id, const std::string& msg_data)
{
	// 将字节消息解析为 JSON 格式
	Json::Value src_root;
	Json::Reader reader;
	reader.parse(msg_data, src_root);
	auto uid = src_root["uid"].asInt();
	auto touid = src_root["touid"].asInt();
	auto applyname = src_root["applyname"].asString();
	auto bakname = src_root["backname"].asString();

	Json::Value root;	// 返回给客户端的消息
	root["error"] = ErrorCodes::SUCCESS;
	Defer defer([this, &root, session]() {
		std::string return_str = root.toStyledString();
		session->Send(return_str, MSG_IDS::ID_ADD_FRIEND_RSP);
		});

	// 向数据库中插入添加好友的条目
	MysqlMgr::GetInstance()->AddFriendApply(uid, touid);
	// 查询 redis 查找 touid 对应的 server ip
	std::string to_ip;
	if (!RedisMgr::GetInstance()->Get(USER_IP_PREFIX + std::to_string(touid), to_ip))
	{
		root["error"] = ErrorCodes::UID_INVALID;
		std::cout << "redis doesn't exist user with uid " << touid << std::endl;
		return;
	}

	auto apply_info = std::make_shared<UserInfo>();
	bool b_info = _GetBaseInfo(USER_BASE_INFO + std::to_string(uid), uid, apply_info);

	auto& cfg = ConfigMgr::Inst();
	auto self_name = cfg["SelfServer"]["NAME"];

	// recver 在本服务器，则直接通知对方有申请消息
	if (to_ip == self_name)
	{
		auto session = UserMgr::GetInstance()->getSession(touid);
		// 在内存中则直接发送通知对方
		if (session)
		{
			Json::Value notify;
			notify["error"] = ErrorCodes::SUCCESS;
			notify["applyuid"] = uid;
			notify["name"] = applyname;
			notify["desc"] = "";
			if (b_info)
			{
				notify["gender"] = apply_info->gender;
				notify["icon"] = apply_info->icon;
				notify["nickname"] = apply_info->nickname;
			}
			session->Send(notify.toStyledString(), MSG_IDS::ID_NOTIFY_ADD_FRIEND_REQ);
			std::cout << "apply uid: " << uid << "and to uid: " << touid << " are on the same server!\n";
		}
		return;
	}

	// recver 在其它服务器，则通过 gRPC 将请求消息转发给对应的服务器
	AddFriendReq add_req;
	add_req.set_applyuid(uid);
	add_req.set_touid(touid);
	add_req.set_name(applyname);
	add_req.set_desc("");
	if (b_info)
	{
		add_req.set_gender(apply_info->gender);
		add_req.set_nick(apply_info->nickname);
		add_req.set_icon(apply_info->icon);
	}
	// 发送通知
	ChatGrpcClient::GetInstance()->NotifyAddFriend(to_ip, add_req);
	return;
}

/// <summary>
/// 
/// </summary>
void LogicSystem::_AuthFriendApply(std::shared_ptr<CSession> session, const short& msg_id, const std::string& msg_data)
{
	// 将字节消息解析为 JSON 格式
	Json::Value src_root;
	Json::Reader reader;
	reader.parse(msg_data, src_root);
	auto uid = src_root["fromuid"].asInt();
	auto touid = src_root["touid"].asInt();
	auto back_name = src_root["backname"].asString();
	std::cout << "from " << uid << " auth friend to " << touid << std::endl;

	Json::Value root;	// 返回给客户端的消息
	root["error"] = ErrorCodes::SUCCESS;
	Defer defer([this, &root, session]() {
		std::string return_str = root.toStyledString();
		session->Send(return_str, MSG_IDS::ID_AUTH_FRIEND_RSP);
		});

	// 查找用户信息
	auto user_info = std::make_shared<UserInfo>();
	if (!_GetBaseInfo(USER_BASE_INFO + std::to_string(touid), touid, user_info))
	{
		root["error"] = ErrorCodes::UID_INVALID;
		return;
	}
	root["uid"] = user_info->uid;
	root["gender"] = user_info->gender;
	root["name"] = user_info->name;
	root["nickname"] = user_info->nickname;
	root["icon"] = user_info->icon;

	// 更新数据库中好友申请的状态
	MysqlMgr::GetInstance()->AuthFriendApply(uid, touid);
	// 更新数据库添加好友
	MysqlMgr::GetInstance()->AddFriend(uid, touid, back_name);

	// 通知另一方客户端，好友申请已通过
	std::string to_ip;
	// 查询 redis 查找 touid 对应的 server ip
	if (!RedisMgr::GetInstance()->Get(USER_IP_PREFIX + std::to_string(touid), to_ip))	
	{
		root["error"] = ErrorCodes::UID_INVALID;
		std::cout << "redis doesn't exist user with uid " << touid << std::endl;
		return;
	}
	auto& cfg = ConfigMgr::Inst();
	auto self_name = cfg["SelfServer"]["NAME"];
	// recver 在本服务器，则直接通知对方有申请消息
	if (to_ip == self_name)
	{
		auto session = UserMgr::GetInstance()->getSession(touid);
		// 在内存中则直接发送通知对方
		if (session)
		{
			Json::Value notify;
			notify["error"] = ErrorCodes::SUCCESS;
			notify["fromuid"] = uid;
			notify["touid"] = touid;
			auto user_info = std::make_shared<UserInfo>();
			if (!_GetBaseInfo(USER_BASE_INFO + std::to_string(uid), uid, user_info))
			{
				notify["error"] = ErrorCodes::UID_INVALID;
			}
			notify["name"] = user_info->name;
			notify["nickname"] = user_info->nickname;
			notify["icon"] = user_info->icon;
			notify["gender"] = user_info->gender;
			session->Send(notify.toStyledString(), MSG_IDS::ID_NOTIFY_AUTH_FRIEND_REQ);
		}
		return;
	}

	// recver 在其它服务器，则通过 gRPC 将请求消息转发给对应的服务器
	AuthFriendReq auth_req;
	auth_req.set_fromuid(uid);
	auth_req.set_touid(touid);
	// 发送通知
	ChatGrpcClient::GetInstance()->NotifyAuthFriend(to_ip, auth_req);
	return;
}

/// <summary>
/// 处理 text 消息的转发
/// </summary>
/// <param name="session"></param>
/// <param name="msg_id"></param>
/// <param name="msg_data"></param>
void LogicSystem::_DealChatTextMsg(std::shared_ptr<CSession> session, const short& msg_id, const std::string& msg_data)
{
	// 将字节消息解析为 JSON 格式
	Json::Value src_root;
	Json::Reader reader;
	reader.parse(msg_data, src_root);
	auto uid = src_root["fromuid"].asInt();
	auto touid = src_root["touid"].asInt();
	const Json::Value  arrays = src_root["text_array"];

	Json::Value rtvalue;
	rtvalue["error"] = ErrorCodes::SUCCESS;
	rtvalue["fromuid"] = uid;
	rtvalue["touid"] = touid;
	rtvalue["text_array"] = arrays;
	Defer defer([this, &rtvalue, session]() {
		std::string return_str = rtvalue.toStyledString();
		session->Send(return_str, MSG_IDS::ID_TEXT_CHAT_MSG_RSP);
		});


	std::string to_ip;
	// 查询 redis 查找 touid 对应的 server ip
	if (!RedisMgr::GetInstance()->Get(USER_IP_PREFIX + std::to_string(touid), to_ip))
	{
		rtvalue["error"] = ErrorCodes::UID_INVALID;
		std::cout << "redis doesn't exist user with uid " << touid << std::endl;
		return;
	}
	auto& cfg = ConfigMgr::Inst();
	auto self_name = cfg["SelfServer"]["NAME"];
	// recver 在本服务器，则直接通知对方有申请消息
	if (to_ip == self_name)
	{
		auto session = UserMgr::GetInstance()->getSession(touid);
		// 在内存中则直接发送通知对方
		if (session)
		{
			session->Send(rtvalue.toStyledString(), MSG_IDS::ID_NOTIFY_TEXT_CHAT_MSG_REQ);
		}
		return;
	}

	// recver 在其它服务器，则通过 gRPC 将请求消息转发给对应的服务器
	TextChatMsgReq text_msg_req;
	text_msg_req.set_fromuid(uid);
	text_msg_req.set_touid(touid);
	for (const auto& txt_obj : arrays) 
	{
		auto content = txt_obj["content"].asString();
		auto msgid = txt_obj["msgid"].asString();
		std::cout << "content is " << content << std::endl;
		std::cout << "msgid is " << msgid << std::endl;
		auto* text_msg = text_msg_req.add_textmsgs();
		text_msg->set_msgid(msgid);
		text_msg->set_msgcontent(content);
	}
	// 发送通知
	ChatGrpcClient::GetInstance()->NotifyTextChatMsg(to_ip, text_msg_req, rtvalue);
	return;
}


/**
 * .
 * 
 * \param base_key
 * \param uid
 * \param user_info
 * \return 
 */
bool LogicSystem::_GetBaseInfo(const std::string& base_key, int uid, std::shared_ptr<UserInfo>& user_info)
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
		redis_root["description"] = user_info->desc;
		redis_root["gender"] = user_info->gender;
		redis_root["icon"] = user_info->icon;
		RedisMgr::GetInstance()->Set(base_key, redis_root.toStyledString());
	}
	return true;
}

/// <summary>
/// 从数据库中查询用户的基本信息，并以 JSON 格式写入 root
/// </summary>
/// <param name="uid">uid</param>
/// <param name="root">传出参数</param>
bool LogicSystem::_GetUserByUID(int uid, Json::Value& root)
{
	root["error"] = ErrorCodes::SUCCESS;
	// 优先从 redis 中查询用户信息
	std::string info_str;
	if (RedisMgr::GetInstance()->Get(USER_BASE_INFO + std::to_string(uid), info_str))
	{
		Json::Value src_root;
		Json::Reader reader;
		reader.parse(info_str, src_root);
		// 返回数据
		root["uid"] = src_root["uid"].asInt();
		root["gender"] = src_root["gender"].asInt();
		root["name"] = src_root["name"].asString();
		root["nickname"] = src_root["nickname"].asString();
		root["passwd"] = src_root["passwd"].asString();
		root["email"] = src_root["email"].asString();
		root["desc"] = src_root["desc"].asString();
		root["icon"] = src_root["icon"].asString();
		std::cout << info_str << std::endl;
		return true;
	}

	// redis 中没有则查询 mysql
	std::shared_ptr<UserInfo> user_info = nullptr;
	user_info = MysqlMgr::GetInstance()->GetUser(uid);
	if (user_info == nullptr)
	{
		root["error"] = ErrorCodes::UID_INVALID;
		return false;
	}
	// 将 mysql 中的内容写入 redis 缓存
	Json::Value redis_root;
	redis_root["uid"] = user_info->uid;
	redis_root["passwd"] = user_info->passwd;
	redis_root["name"] = user_info->name;
	redis_root["email"] = user_info->email;
	redis_root["nickname"] = user_info->nickname;
	redis_root["desc"] = user_info->desc;
	redis_root["gender"] = user_info->gender;
	redis_root["icon"] = user_info->icon;
	RedisMgr::GetInstance()->Set(USER_BASE_INFO + std::to_string(uid), redis_root.toStyledString());

	// 返回数据
	root["uid"] = user_info->uid;
	root["gender"] = user_info->gender;
	root["name"] = user_info->name;
	root["nickname"] = user_info->nickname;
	root["passwd"] = user_info->passwd;
	root["email"] = user_info->email;
	root["desc"] = user_info->desc;
	root["icon"] = user_info->icon;
	return true;
}

// 从 mysql 获取好友申请列表
bool LogicSystem::_GetFriendApplyInfo(int touid, std::vector<std::shared_ptr<ApplyInfo>>& list, int begin, int limit)
{
	return MysqlMgr::GetInstance()->GetApplyList(touid, list, begin, limit);
}

bool LogicSystem::_GetFriendList(int self_id, std::vector<std::shared_ptr<UserInfo>>& user_list)
{
	return MysqlMgr::GetInstance()->GetFriendList(self_id, user_list);
}
