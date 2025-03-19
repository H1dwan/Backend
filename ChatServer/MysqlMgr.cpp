#include "MysqlMgr.h"

MysqlMgr::~MysqlMgr()
{
}

int MysqlMgr::RegUser(const std::string& name, const std::string& email, const std::string& passwd)
{
    return this->_dao.RegUser(name, email, passwd);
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

int MysqlMgr::GetUIDByName(const std::string& name)
{
    return this->_dao.GetUIDByName(name);
}

std::shared_ptr<UserInfo> MysqlMgr::GetUser(int uid)
{
    return this->_dao.GetUser(uid);
}

bool MysqlMgr::AddFriendApply(const int& from, const int& to)
{
    return this->_dao.AddFriendApply(from, to);
}

bool MysqlMgr::AuthFriendApply(const int& from, const int& to)
{
    return this->_dao.AuthFriendApply(from, to);
}

bool MysqlMgr::AddFriend(const int& from, const int& to, std::string back_name)
{
    return this->_dao.AddFriend(from, to, back_name);
}

bool MysqlMgr::GetApplyList(int touid, std::vector<std::shared_ptr<ApplyInfo>>& apply_list, int begin, int limit)
{
    return this->_dao.GetApplyList(touid, apply_list, begin, limit);
}

bool MysqlMgr::GetFriendList(int self_id, std::vector<std::shared_ptr<UserInfo>>& user_info_list)
{
    return this->_dao.GetFriendList(self_id, user_info_list);
}
