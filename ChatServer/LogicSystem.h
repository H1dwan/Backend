/*****************************************************************//**
 * \file   LogicSystem.h
 * \brief  逻辑层，处理客户端和ChatServer间的具体业务逻辑
 * 
 * \author 11361
 * \date   December 2024
 *********************************************************************/
#pragma once
#include <cstdint>
#include <map>
#include <vector>
#include <functional>
#include "CSession.h"
#include "Singleton.hpp"
#include "data.h"


class LogicSystem : public Singleton<LogicSystem>
{
	friend class Singleton<LogicSystem>;
public:
	// uint16_t 为 msg_id，string 为 RecvNode 中的数据
	using FunCallBack = std::function<void(std::shared_ptr<CSession>, uint16_t, const std::string&)>;

	~LogicSystem();
	void PostMsgToQue(std::shared_ptr<LogicNode> msg);

private:
	LogicSystem();
	void _DealMsg();

	void _RegisterCallback();
	void _LoginHandler(std::shared_ptr<CSession> session, uint16_t msg_id, const std::string& msg_data);
	void _SearchInfo(std::shared_ptr<CSession> session, const short& msg_id, const std::string& msg_data);
	void _AddFriendApply(std::shared_ptr<CSession> session, const short& msg_id, const std::string& msg_data);
	void _AuthFriendApply(std::shared_ptr<CSession> session, const short& msg_id, const std::string& msg_data);
	void _DealChatTextMsg(std::shared_ptr<CSession> session, const short& msg_id, const std::string& msg_data);

	bool _GetBaseInfo(const std::string& base_key, int uid, std::shared_ptr<UserInfo>& user_info);
	bool _GetUserByUID(int uid, Json::Value& root);
	bool _GetFriendApplyInfo(int touid, std::vector<std::shared_ptr<ApplyInfo>>& list, int begin = 0, int limit = 10);
	bool _GetFriendList(int self_id, std::vector<std::shared_ptr<UserInfo>>& user_list);

private:
	bool _b_stop;
	std::thread _worker_thread;
	std::map<uint16_t, FunCallBack> _fun_callbacks;		// key 是 msg_id，val 是处理该类型数据的回调函数

	std::queue<std::shared_ptr<LogicNode>> _msg_que;	// 消息队列
	std::mutex _mutex;
	std::condition_variable _cond;
};

