#pragma once
#include "const.h"
#include "MysqlDAO.h"


class MysqlMgr : public Singleton<MysqlMgr>
{
	friend class Singleton<MysqlMgr>;
public:
	~MysqlMgr();
	int RegUser(const std::string& name, const std::string& email, const std::string& passwd);
	int RegUserTransaction(const std::string& name, const std::string& email,
		const std::string& passwd, const std::string& icon);
	bool CheckEmail(const std::string& name, const std::string& email);
	bool UpdatePwd(const std::string& name, const std::string& pwd);
	bool CheckPwd(const std::string& email, const std::string& pwd, UserInfo& user_info);

private:
	MysqlMgr() = default;

private:
	MysqlDAO _dao;
};

