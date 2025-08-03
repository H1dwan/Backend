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
	// ��0��Ϊ1����֪ͨ�ź�
	if (_msg_que.size() == 1)
	{
		lock.unlock();
		_cond.notify_one();
	}
}

/**
 * �ڹ����߳�������ѭ���ش���Ϣ������ȡ����Ϣ��������Ӧ�Ļص��������д����ֱ�� _b_stop ������Ϊ true.
 * 
 */
void LogicSystem::_DealMsg()
{
	while (true)
	{
		std::unique_lock<std::mutex> lock(_mutex);

		// ����Ϊ���ҷ���δֹͣ�������������������ȴ����ͷ���
		while (_msg_que.empty() && !_b_stop)
		{
			_cond.wait(lock);
		}

		// ���в�Ϊ�յ�����ֹͣ����˳��ִ�����д��������Ϣ��ִ������˳����ѭ��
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

		// ���в�Ϊ���ҷ���δֹͣ����˳��ִ�ж����е�ÿ����Ϣ�ڵ�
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
/// ����ͻ��˵ĵ�¼����
/// </summary>
void LogicSystem::_LoginHandler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data)
{
	// ���ֽ���Ϣ����Ϊ JSON ��ʽ
	Json::Value src_root;
	Json::Reader reader;
	reader.parse(msg_data, src_root);
	auto uid = src_root["uid"].asInt();
	auto token = src_root["token"].asString();
	std::cout << "user login uid is  " << uid << " user token  is " << token << std::endl;

	Json::Value root;	// ���ظ��ͻ��˵���Ϣ
	// ʹ�� defer ��ʵ���뿪��������Զ�����
	Defer defer([this, &root, session]() {
		std::string return_str = root.toStyledString();
		session->Send(return_str, MSG_IDS::MSG_CHAT_LOGIN_RSP);
		});

	// �� redis ��ȡ�û� token ������֤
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
	
	// uid ��֤
	std::string base_key = USER_BASE_INFO + std::to_string(uid);
	auto user_info = std::make_shared<UserInfo>();
	// TODO: ��д GetBaseInfo ʵ��ͳһ GetUserByUID
	if (!_GetBaseInfo(base_key, uid, user_info))
	{
		root["error"] = ErrorCodes::UID_INVALID;
		return;
	}
	// ��֤�ɹ�
	root["error"] = ErrorCodes::SUCCESS;
	root["uid"] = uid;
	root["gender"] = user_info->gender;
	root["name"] = user_info->name;
	root["email"] = user_info->email;
	root["passwd"] = user_info->passwd;
	root["nickname"] = user_info->nickname;
	root["desc"] = user_info->desc;
	root["icon"] = user_info->icon;

	// �� mysql ���ݿ��ȡ�����б�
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

	// ��ȡ�����б�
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

	// ���� Redis �� ChatServer �ĵ�¼����
	std::string server_name = ConfigMgr::Inst()["SelfServer"]["NAME"];
	auto rd_res = RedisMgr::GetInstance()->HGet(LOGIN_COUNT, server_name);	// �� Redis ��ȡ��¼��
	int count = rd_res.empty() ? 1 : std::stoi(rd_res) + 1;
	RedisMgr::GetInstance()->HSet(LOGIN_COUNT, server_name, std::to_string(count));	// ���µ�¼��

	// �� Session �� �û�UID��
	session->SetUserUID(uid);
	// Ϊ�û����õ�¼ip server�����֣�����uid�ҵ��û����ڷ�������
	std::string ipkey = USER_IP_PREFIX + std::to_string(uid);
	RedisMgr::GetInstance()->Set(ipkey, server_name);
	// uid��session�󶨹���, �����Ժ����˲���
	UserMgr::GetInstance()->setUserSession(uid, session);
}

/// <summary>
/// ���������û�����
/// </summary>
/// <param name="session"></param>
/// <param name="msg_id"></param>
/// <param name="msg_data"></param>
void LogicSystem::_SearchInfo(std::shared_ptr<CSession> session, const short& msg_id, const std::string& msg_data)
{
	// ���ֽ���Ϣ����Ϊ JSON ��ʽ
	Json::Value src_root;
	Json::Reader reader;
	reader.parse(msg_data, src_root);
	auto uid_str = src_root["uid"].asString();	// ������UID�����û���name
	std::cout << "user SearchInfo uid is  " << uid_str << std::endl;

	Json::Value root;	// ���ظ��ͻ��˵���Ϣ
	// ʹ�� defer ��ʵ���뿪��������Զ�����
	Defer defer([this, &root, session]() {
		std::string return_str = root.toStyledString();
		session->Send(return_str, MSG_IDS::ID_SEARCH_USER_RSP);
		});

	// �� uid_str ת���� uid ���в�ѯ
	auto uid = utils::isDigits(uid_str) ? std::stoi(uid_str)
		: MysqlMgr::GetInstance()->GetUIDByName(uid_str);
	_GetUserByUID(uid, root);
	return;
}

/// <summary>
/// ����ͻ��˷�������Ӻ������� ID_ADD_FRIEND_REQ
/// ���ݺ����������������Ը��������ת����
/// </summary>
void LogicSystem::_AddFriendApply(std::shared_ptr<CSession> session, const short& msg_id, const std::string& msg_data)
{
	// ���ֽ���Ϣ����Ϊ JSON ��ʽ
	Json::Value src_root;
	Json::Reader reader;
	reader.parse(msg_data, src_root);
	auto uid = src_root["uid"].asInt();
	auto touid = src_root["touid"].asInt();
	auto applyname = src_root["applyname"].asString();
	auto bakname = src_root["backname"].asString();

	Json::Value root;	// ���ظ��ͻ��˵���Ϣ
	root["error"] = ErrorCodes::SUCCESS;
	Defer defer([this, &root, session]() {
		std::string return_str = root.toStyledString();
		session->Send(return_str, MSG_IDS::ID_ADD_FRIEND_RSP);
		});

	// �����ݿ��в�����Ӻ��ѵ���Ŀ
	MysqlMgr::GetInstance()->AddFriendApply(uid, touid);
	// ��ѯ redis ���� touid ��Ӧ�� server ip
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

	// recver �ڱ�����������ֱ��֪ͨ�Է���������Ϣ
	if (to_ip == self_name)
	{
		auto session = UserMgr::GetInstance()->getSession(touid);
		// ���ڴ�����ֱ�ӷ���֪ͨ�Է�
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

	// recver ����������������ͨ�� gRPC ��������Ϣת������Ӧ�ķ�����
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
	// ����֪ͨ
	ChatGrpcClient::GetInstance()->NotifyAddFriend(to_ip, add_req);
	return;
}

/// <summary>
/// 
/// </summary>
void LogicSystem::_AuthFriendApply(std::shared_ptr<CSession> session, const short& msg_id, const std::string& msg_data)
{
	// ���ֽ���Ϣ����Ϊ JSON ��ʽ
	Json::Value src_root;
	Json::Reader reader;
	reader.parse(msg_data, src_root);
	auto uid = src_root["fromuid"].asInt();
	auto touid = src_root["touid"].asInt();
	auto back_name = src_root["backname"].asString();
	std::cout << "from " << uid << " auth friend to " << touid << std::endl;

	Json::Value root;	// ���ظ��ͻ��˵���Ϣ
	root["error"] = ErrorCodes::SUCCESS;
	Defer defer([this, &root, session]() {
		std::string return_str = root.toStyledString();
		session->Send(return_str, MSG_IDS::ID_AUTH_FRIEND_RSP);
		});

	// �����û���Ϣ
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

	// �������ݿ��к��������״̬
	MysqlMgr::GetInstance()->AuthFriendApply(uid, touid);
	// �������ݿ���Ӻ���
	MysqlMgr::GetInstance()->AddFriend(uid, touid, back_name);

	// ֪ͨ��һ���ͻ��ˣ�����������ͨ��
	std::string to_ip;
	// ��ѯ redis ���� touid ��Ӧ�� server ip
	if (!RedisMgr::GetInstance()->Get(USER_IP_PREFIX + std::to_string(touid), to_ip))	
	{
		root["error"] = ErrorCodes::UID_INVALID;
		std::cout << "redis doesn't exist user with uid " << touid << std::endl;
		return;
	}
	auto& cfg = ConfigMgr::Inst();
	auto self_name = cfg["SelfServer"]["NAME"];
	// recver �ڱ�����������ֱ��֪ͨ�Է���������Ϣ
	if (to_ip == self_name)
	{
		auto session = UserMgr::GetInstance()->getSession(touid);
		// ���ڴ�����ֱ�ӷ���֪ͨ�Է�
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

	// recver ����������������ͨ�� gRPC ��������Ϣת������Ӧ�ķ�����
	AuthFriendReq auth_req;
	auth_req.set_fromuid(uid);
	auth_req.set_touid(touid);
	// ����֪ͨ
	ChatGrpcClient::GetInstance()->NotifyAuthFriend(to_ip, auth_req);
	return;
}

/// <summary>
/// ���� text ��Ϣ��ת��
/// </summary>
/// <param name="session"></param>
/// <param name="msg_id"></param>
/// <param name="msg_data"></param>
void LogicSystem::_DealChatTextMsg(std::shared_ptr<CSession> session, const short& msg_id, const std::string& msg_data)
{
	// ���ֽ���Ϣ����Ϊ JSON ��ʽ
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
	// ��ѯ redis ���� touid ��Ӧ�� server ip
	if (!RedisMgr::GetInstance()->Get(USER_IP_PREFIX + std::to_string(touid), to_ip))
	{
		rtvalue["error"] = ErrorCodes::UID_INVALID;
		std::cout << "redis doesn't exist user with uid " << touid << std::endl;
		return;
	}
	auto& cfg = ConfigMgr::Inst();
	auto self_name = cfg["SelfServer"]["NAME"];
	// recver �ڱ�����������ֱ��֪ͨ�Է���������Ϣ
	if (to_ip == self_name)
	{
		auto session = UserMgr::GetInstance()->getSession(touid);
		// ���ڴ�����ֱ�ӷ���֪ͨ�Է�
		if (session)
		{
			session->Send(rtvalue.toStyledString(), MSG_IDS::ID_NOTIFY_TEXT_CHAT_MSG_REQ);
		}
		return;
	}

	// recver ����������������ͨ�� gRPC ��������Ϣת������Ӧ�ķ�����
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
	// ����֪ͨ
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
	// ���ȴ� redis �в�ѯ�û���Ϣ(JSON��ʽ���ַ���)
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
	else	//redis ��û�����ѯ mysql
	{
		std::shared_ptr<UserInfo> p_user_info = nullptr;
		p_user_info = MysqlMgr::GetInstance()->GetUser(uid);
		if (p_user_info == nullptr)
		{
			return false;
		}
		// �����ݴ���
		user_info = p_user_info;
		// �� mysql �е�����д�� redis ����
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
/// �����ݿ��в�ѯ�û��Ļ�����Ϣ������ JSON ��ʽд�� root
/// </summary>
/// <param name="uid">uid</param>
/// <param name="root">��������</param>
bool LogicSystem::_GetUserByUID(int uid, Json::Value& root)
{
	root["error"] = ErrorCodes::SUCCESS;
	// ���ȴ� redis �в�ѯ�û���Ϣ
	std::string info_str;
	if (RedisMgr::GetInstance()->Get(USER_BASE_INFO + std::to_string(uid), info_str))
	{
		Json::Value src_root;
		Json::Reader reader;
		reader.parse(info_str, src_root);
		// ��������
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

	// redis ��û�����ѯ mysql
	std::shared_ptr<UserInfo> user_info = nullptr;
	user_info = MysqlMgr::GetInstance()->GetUser(uid);
	if (user_info == nullptr)
	{
		root["error"] = ErrorCodes::UID_INVALID;
		return false;
	}
	// �� mysql �е�����д�� redis ����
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

	// ��������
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

// �� mysql ��ȡ���������б�
bool LogicSystem::_GetFriendApplyInfo(int touid, std::vector<std::shared_ptr<ApplyInfo>>& list, int begin, int limit)
{
	return MysqlMgr::GetInstance()->GetApplyList(touid, list, begin, limit);
}

bool LogicSystem::_GetFriendList(int self_id, std::vector<std::shared_ptr<UserInfo>>& user_list)
{
	return MysqlMgr::GetInstance()->GetFriendList(self_id, user_list);
}
