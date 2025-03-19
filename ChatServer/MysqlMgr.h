#pragma once
#include "const.h"
#include "MysqlDAO.h"

// 对外的 Mysql 管理类, 其实现在 MysqlDAO 中
class MysqlMgr : public Singleton<MysqlMgr>
{
	friend class Singleton<MysqlMgr>;
public:
	~MysqlMgr();
	int RegUser(const std::string& name, const std::string& email, const std::string& passwd);
	bool CheckEmail(const std::string& name, const std::string& email);
	bool UpdatePwd(const std::string& name, const std::string& pwd);
	bool CheckPwd(const std::string& email, const std::string& pwd, UserInfo& user_info);

	int GetUIDByName(const std::string& name);
	std::shared_ptr<UserInfo> GetUser(int uid);

	bool AddFriendApply(const int& from, const int& to);
	bool AuthFriendApply(const int& from, const int& to);
	bool AddFriend(const int& from, const int& to, std::string back_name);

	bool GetApplyList(int touid, std::vector<std::shared_ptr<ApplyInfo>>& apply_list, int begin, int limit = 10);
	bool GetFriendList(int self_id, std::vector<std::shared_ptr<UserInfo>>& user_info_list);

private:
	MysqlMgr() = default;

private:
	MysqlDAO _dao;
};

