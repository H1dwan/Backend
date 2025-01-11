#include "LogicSystem.h"
#include <json/value.h>
#include <json/reader.h>
#include "const.h"
#include "RedisMgr.h"
#include "MysqlMgr.h"
#include "ConfigMgr.h"
#include "UserMgr.h"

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
}

/**
 * 处理客户端的登录请求.
 * 
 * \param session
 * \param msg_id
 * \param msg_data
 */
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
		root["error"] = ErrorCodes::UID_INVALID;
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

	// TODO: 从数据库获取申请列表

	// TODO: 获取好友列表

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
		redis_root["desc"] = user_info->desc;
		redis_root["gender"] = user_info->gender;
		redis_root["icon"] = user_info->icon;
		RedisMgr::GetInstance()->Set(base_key, redis_root.toStyledString());
	}

	return true;
}
