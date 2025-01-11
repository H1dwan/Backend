#include "MysqlMgr.h"

MysqlMgr::~MysqlMgr()
{
}

int MysqlMgr::RegUser(const std::string& name, const std::string& email, const std::string& passwd)
{
    return this->_dao.RegUser(name, email, passwd);
}

int MysqlMgr::RegUserTransaction(const std::string& name, const std::string& email, const std::string& passwd, const std::string& icon)
{
    return this->_dao.RegUserTransaction(name, email, passwd, icon);
}

bool MysqlMgr::CheckEmail(const std::string& name, const std::string& email)
{
    return this->_dao.CheckEmail(name, email);
}

bool MysqlMgr::UpdatePwd(const std::string& name, const std::string& pwd)
{
    return this->_dao.UpdatePwd(name, pwd);
}

bool MysqlMgr::CheckPwd(const std::string& email, const std::string& pwd, UserInfo& user_info)
{
    return this->_dao.CheckPwd(email, pwd, user_info);
}
