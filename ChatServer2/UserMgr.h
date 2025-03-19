/*****************************************************************//**
 * \file   UserMgr.h
 * \brief  单例类，用于管理用户会话，提供根据 uid 对用户会话的获取、设置和
 *		   删除功能，并确保线程安全。
 * 
 * \author 11361
 * \date   January 2025
 *********************************************************************/
#pragma once

#include <unordered_map>
#include "Singleton.hpp"

class CSession;

class UserMgr : public Singleton<UserMgr>
{
	friend class Singleton<UserMgr>;
public:
	~UserMgr();

	std::shared_ptr<CSession> getSession(int uid);
	void setUserSession(int uid, std::shared_ptr<CSession> session);
	void rmvUserSession(int uid);

private:
	UserMgr();
	
private:
	std::mutex _session_mtx;
	// uid 和 session 的映射，存储了本服务器上登录的用户
	std::unordered_map<int, std::shared_ptr<CSession>> _uid_to_session;	// 对该变量的操作必须加锁
};

