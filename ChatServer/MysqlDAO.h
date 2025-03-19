#pragma once
#include <vector>
#include <jdbc/mysql_connection.h>
#include "const.h"
#include "data.h"

// 对 sql::Connection 的一层封装
struct SqlConnection
{
	std::unique_ptr<sql::Connection> _conn;
	int64_t _last_op_time;	// 记录上次操作的时间（Mysql会自动断开长时间未操作的连接）

	SqlConnection(sql::Connection* conn, int64_t last_time) : _conn(conn), _last_op_time(last_time) {}
};

// mysql 连接池
class MysqlPool
{
public:
	MysqlPool(const std::string& url, const std::string& user, const std::string& passwd, 
		const std::string& schema, size_t poolsize);
	~MysqlPool();
	void checkConnection();
	std::unique_ptr<SqlConnection> getConnection();
	void returnConnection(std::unique_ptr<SqlConnection> conn);
	void Close();

private:
	std::string _url;
	std::string _user;
	std::string _passwd;
	std::string _schema;	// 具体的数据库名称

	size_t _poolsize;
	std::atomic<bool> _stop;
	std::queue<std::unique_ptr<SqlConnection>> _pool;
	std::mutex _mutex;
	std::condition_variable _cond;

	std::thread _check_thread;	// 用于数据库连接心跳检测的线程
};


// DAO "Data Abstract Object" 对 MysqlPool 的功能封装
class MysqlDAO
{
public:
	MysqlDAO();
	~MysqlDAO();

	int RegUser(const std::string& name, const std::string& email, const std::string& passwd);
	bool CheckEmail(const std::string& name, const std::string& email);
	bool UpdatePwd(const std::string& name, const std::string& new_pwd);
	bool CheckPwd(const std::string& email, const std::string& pwd, struct UserInfo& user_info);

	int GetUIDByName(const std::string& name);
	std::shared_ptr<UserInfo> GetUser(int uid);

	bool AddFriendApply(const int& from, const int& to);
	bool AuthFriendApply(const int& from, const int& to);
	bool AddFriend(const int& from, const int& to, std::string back_name);

	bool GetApplyList(int touid, std::vector<std::shared_ptr<ApplyInfo>>& apply_list, int begin, int limit);
	bool GetFriendList(int self_id, std::vector<std::shared_ptr<UserInfo>>& user_info_list);

private:
	std::unique_ptr<MysqlPool> _pool;
};

