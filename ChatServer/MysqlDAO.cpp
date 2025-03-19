#include "MysqlDAO.h"
#include <jdbc/mysql_driver.h>
#include <jdbc/cppconn/prepared_statement.h>
#include <jdbc/cppconn/resultset.h>
#include <jdbc/cppconn/statement.h>
#include <jdbc/cppconn/exception.h>
#include "ConfigMgr.h"


MysqlPool::MysqlPool(const std::string& url, const std::string& user, const std::string& passwd, 
	const std::string& schema, size_t poolsize) : _url(url), _user(user), _passwd(passwd), 
	_schema(schema), _poolsize(poolsize), _stop(false)
{
	try
	{
		// 初始化连接池
		for (size_t i = 0; i < _poolsize; ++i)
		{
			sql::mysql::MySQL_Driver* driver = sql::mysql::get_mysql_driver_instance();
			auto* conn = driver->connect(this->_url, this->_user, this->_passwd);
			conn->setSchema(this->_schema);
			// 获取当前时间戳
			auto currentTime = std::chrono::system_clock::now().time_since_epoch();
			// 将时间戳转换为秒
			long long timestamp = std::chrono::duration_cast<std::chrono::seconds>(currentTime).count();
			// 将连接压入池内
			this->_pool.push(std::make_unique<SqlConnection>(conn, timestamp));
		}

		// 初始化检测线程，每60s检测一次连接是否活跃
		this->_check_thread = std::thread([this]() {
			while (!this->_stop)
			{
				// checkConnection();
				std::this_thread::sleep_for(std::chrono::seconds(60));
			}
		});
		this->_check_thread.detach();
	}
	catch (const sql::SQLException& e)
	{
		// 处理异常
		std::cout << "mysql pool init failed, error is " << e.what() << std::endl;
	}
}

MysqlPool::~MysqlPool()
{
	std::lock_guard<std::mutex> lock(this->_mutex);
	//Close();
	while (!this->_pool.empty())
	{
		this->_pool.pop();
	}
}

void MysqlPool::checkConnection()
{
	std::lock_guard<std::mutex> lock(this->_mutex);
	size_t poolsize = this->_pool.size();
	// 获取当前时间戳
	auto currentTime = std::chrono::system_clock::now().time_since_epoch();
	// 将时间戳转换为秒
	long long timestamp = std::chrono::duration_cast<std::chrono::seconds>(currentTime).count();

	for (size_t i = 0; i < poolsize; ++i)
	{
		auto conn = std::move(this->_pool.front());
		this->_pool.pop();

		// 调用 Defer 类实现自动将连接放回池中
		Defer defer([this, &conn]() {
			this->_pool.push(std::move(conn));
			});

		// 操作间隔小于5s，则跳过
		if (timestamp - conn->_last_op_time < 5)
		{
			continue;
		}
		// 操作间隔大于5s，则发送一条语句保活，失败则重新建立连接
		try
		{
			std::unique_ptr<sql::Statement> stmt(conn->_conn->createStatement());
			stmt->executeQuery("SELECT 1");
			conn->_last_op_time = timestamp;
			std::cout << "execute timer alive query , cur is " << timestamp << std::endl;
		}
		catch (const sql::SQLException& e)
		{
			std::cout << "Error keeping connection alive: " << e.what() << std::endl;
			// 重新创建连接并替换旧的连接
			sql::mysql::MySQL_Driver* driver = sql::mysql::get_mysql_driver_instance();
			auto* new_conn = driver->connect(this->_url, this->_user, this->_passwd);
			new_conn->setSchema(this->_schema);
			conn->_conn.reset(new_conn);
			conn->_last_op_time = timestamp;
		}
	}
}

std::unique_ptr<SqlConnection> MysqlPool::getConnection()
{
	std::unique_lock<std::mutex> lock(this->_mutex);
	this->_cond.wait(lock, [this]() {
		if (this->_stop)
		{
			return true;
		}
		return !this->_pool.empty();
	});

	if (this->_stop)
	{
		return nullptr;
	}

	std::unique_ptr<SqlConnection> conn(std::move(this->_pool.front()));
	this->_pool.pop();
	return conn;
}

void MysqlPool::returnConnection(std::unique_ptr<SqlConnection> conn)
{
	std::lock_guard<std::mutex> lock(this->_mutex);
	if (this->_stop)
	{
		return;
	}
	this->_pool.push(std::move(conn));
	this->_cond.notify_one();
}

void MysqlPool::Close()
{
	this->_stop = true;
	this->_cond.notify_all();
}


MysqlDAO::MysqlDAO()
{
	auto& gCfgMgr = ConfigMgr::Inst();
	const auto host = gCfgMgr["Mysql"]["HOST"];
	const auto port = gCfgMgr["Mysql"]["PORT"];
	const auto passwd = gCfgMgr["Mysql"]["PASSWD"];
	const auto schema = gCfgMgr["Mysql"]["SCHEMA"];
	const auto user = gCfgMgr["Mysql"]["USER"];
	this->_pool.reset(new MysqlPool(host + ":" + port, user, passwd, schema, 5));
}

MysqlDAO::~MysqlDAO()
{
	this->_pool->Close();
}

/// <summary>
///	注册用户
/// </summary>
/// <param name="name"></param>
/// <param name="email"></param>
/// <param name="passwd"></param>
/// <returns> 用户在数据库的 uid </returns>
int MysqlDAO::RegUser(const std::string& name, const std::string& email, const std::string& passwd)
{
	auto conn = this->_pool->getConnection();
	if (conn == nullptr)
	{
		std::cout << "can't get Mysql connection!" << std::endl;
		return -1;
	}

	Defer defer([&conn, this]() {
		_pool->returnConnection(std::move(conn));
		});

	try
	{
		// 准备调用存储过程
		std::unique_ptr<sql::PreparedStatement> stmt(conn->_conn->prepareStatement("CALL reg_user(?,?,?,@result)"));
		// 设置输入参数
		stmt->setString(1, name);
		stmt->setString(2, email);
		stmt->setString(3, passwd);
		// 由于 PreparedStatement 不直接支持注册输出参数，我们需要使用会话变量或其他方法来获取输出参数的值
		// 执行存储过程
		stmt->execute();
		// 如果存储过程设置了会话变量或有其他方式获取输出参数的值，你可以在这里执行SELECT查询来获取它们
		// 例如，如果存储过程设置了一个会话变量@result来存储输出结果，可以这样获取：
		std::unique_ptr<sql::Statement> stmtResult(conn->_conn->createStatement());
		std::unique_ptr<sql::ResultSet> res(stmtResult->executeQuery("SELECT @result AS result"));
		if (res->next())
		{
			int result = res->getInt("result");
			std::cout << "Result: " << result << std::endl;
			this->_pool->returnConnection(std::move(conn));
			return result;
		}
		this->_pool->returnConnection(std::move(conn));
		return -1;
	}
	catch (const sql::SQLException& e)
	{
		std::cerr << "SQLException: " << e.what();
		std::cerr << " (MySQL error code: " << e.getErrorCode();
		std::cerr << ", SQLState: " << e.getSQLState() << " )" << std::endl;
		return -1;
	}
}

bool MysqlDAO::CheckEmail(const std::string& name, const std::string& email)
{
	auto conn = this->_pool->getConnection();
	if (conn == nullptr)
	{
		std::cout << "can't get Mysql connection!" << std::endl;
		return false;
	}

	// 使用 defer 自动回收连接
	Defer defer([this, &conn]() {
		this->_pool->returnConnection(std::move(conn));
		});

	try
	{
		// 准备查询语句（根据用户名查找邮箱）
		std::unique_ptr<sql::PreparedStatement> pstmt(conn->_conn->prepareStatement("SELECT email FROM"
			" user WHERE name = ?"));
		// 绑定参数
		pstmt->setString(1, name);
		// 执行查询
		std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
		// 遍历结果集
		while (res->next())
		{
			std::cout << "Check Email: " << res->getString("email") << std::endl;
			return email == res->getString("email");
		}
	}
	catch (const sql::SQLException& e)
	{
		std::cerr << "SQLException: " << e.what();
		std::cerr << " (MySQL error code: " << e.getErrorCode();
		std::cerr << ", SQLState: " << e.getSQLState() << " )" << std::endl;
		return false;
	}
}

bool MysqlDAO::UpdatePwd(const std::string& name, const std::string& new_pwd)
{
	auto conn = this->_pool->getConnection();
	if (conn == nullptr)
	{
		std::cout << "can't get Mysql connection!" << std::endl;
		return false;
	}

	// 使用 defer 自动回收连接
	Defer defer([this, &conn]() {
		this->_pool->returnConnection(std::move(conn));
		});

	try
	{
		// 准备更新语句（根据用户名更新密码）
		std::unique_ptr<sql::PreparedStatement> pstmt(conn->_conn->prepareStatement("UPDATE user SET passwd = ?"
			" WHERE name = ?"));
		// 绑定参数
		pstmt->setString(1, new_pwd);
		pstmt->setString(2, name);
		// 执行更新
		int update_cnt = pstmt->executeUpdate();
		std::cout << "Updated rows: " << update_cnt << std::endl;
		return update_cnt != 0;
	}
	catch (const sql::SQLException& e)
	{
		std::cerr << "SQLException: " << e.what();
		std::cerr << " (MySQL error code: " << e.getErrorCode();
		std::cerr << ", SQLState: " << e.getSQLState() << " )" << std::endl;
		return false;
	}
}

bool MysqlDAO::CheckPwd(const std::string& email, const std::string& pwd, UserInfo& user_info)
{
	auto conn = this->_pool->getConnection();
	if (conn == nullptr)
	{
		std::cout << "can't get Mysql connection!" << std::endl;
		return false;
	}

	// 使用 defer 自动回收连接
	Defer defer([this, &conn]() {
		this->_pool->returnConnection(std::move(conn));
	});

	try
	{
		// 准备查询语句
		std::unique_ptr<sql::PreparedStatement> pstmt(conn->_conn->prepareStatement("SELECT * FROM user" 
			" WHERE email = ?"));
		// 绑定参数
		pstmt->setString(1, email);
		// 执行查询
		std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
		// 遍历结果集
		std::string origin_pwd;
		while (res->next())
		{
			origin_pwd = res->getString("passwd");
			// 输出查询到的密码
			std::cout << "Password: " << origin_pwd << std::endl;
			break;
		}
		// 密码错误
		if (pwd != origin_pwd)
		{
			return false;
		}
		// 密码正确则返回该用户的信息
		user_info.email = email;
		user_info.name = res->getString("name");
		user_info.uid = res->getInt("uid");
		user_info.passwd = origin_pwd;
		return true;
	}
	catch (const sql::SQLException& e)
	{
		std::cerr << "SQLException: " << e.what();
		std::cerr << " (MySQL error code: " << e.getErrorCode();
		std::cerr << ", SQLState: " << e.getSQLState() << " )" << std::endl;
		return false;
	}
}


/**
 * 根据用户的 NAME 查询到其对应的 UID.
 * 
 * \param name 用户名（唯一）
 * \return	用户ID（唯一）
 */
int MysqlDAO::GetUIDByName(const std::string& name)
{
	auto conn = _pool->getConnection();
	if (conn == nullptr)
	{
		return 0;
	}

	Defer defer([this, &conn]() {
		_pool->returnConnection(std::move(conn));
		});

	try
	{
		// 准备查询语句
		std::unique_ptr<sql::PreparedStatement> pstmt(conn->_conn->prepareStatement("SELECT uid FROM user"
			" WHERE name = ?"));
		// 绑定参数
		pstmt->setString(1, name);
		// 执行查询
		std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
		// 遍历结果集
		int uid = 0;
		while (res->next())
		{
			uid = res->getInt("uid");
			// 输出查询到的 uid
			std::cout << "user " << name << "'s uid is " << std::endl;
			break;
		}
		return uid;
	}
	catch (const sql::SQLException& e)
	{
		std::cerr << "SQLException: " << e.what();
		std::cerr << " (MySQL error code: " << e.getErrorCode();
		std::cerr << ", SQLState: " << e.getSQLState() << " )" << std::endl;
		return 0;
	}
}

/// <summary>
/// 根据 uid 从 mysql 数据库查询用户的基本信息 UserInfo
/// </summary>
/// <param name="uid"></param>
/// <returns>指向 UserInfo 的指针</returns>
std::shared_ptr<UserInfo> MysqlDAO::GetUser(int uid)
{
	auto conn = _pool->getConnection();
	if (conn == nullptr)
	{
		return nullptr;
	}

	Defer defer([this, &conn]() {
		_pool->returnConnection(std::move(conn));
		});

	try
	{
		// 准备SQL语句
		std::unique_ptr<sql::PreparedStatement> pstmt(conn->_conn->prepareStatement("SELECT * FROM user WHERE uid=?"));
		pstmt->setInt(1, uid);
		// 执行查询
		std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
		std::shared_ptr<UserInfo> user_info;
		// 遍历结果集 
		while (res->next())
		{
			user_info.reset(new UserInfo);
			user_info->uid = uid;
			user_info->gender = res->getInt("gender");
			user_info->name = res->getString("name");
			user_info->email = res->getString("email");
			user_info->passwd = res->getString("passwd");
			user_info->nickname = res->getString("nickname");
			user_info->desc = res->getString("description");
			user_info->icon = res->getString("icon");
			break;
		}
		return user_info;
	}
	catch (const sql::SQLException& e)
	{
		std::cerr << "SQLException: " << e.what();
		std::cerr << " (MySQL error code: " << e.getErrorCode();
		std::cerr << ", SQLState: " << e.getSQLState() << " )" << std::endl;
		return nullptr;
	}
}

/// <summary>
/// 向数据库中插入好友请求数据
/// </summary>
/// <param name="from"> sender UID </param>
/// <param name="to"> recver UID </param>
/// <returns></returns>
bool MysqlDAO::AddFriendApply(const int& from, const int& to)
{
	auto conn = _pool->getConnection();
	if (conn == nullptr)
	{
		return false;
	}

	Defer defer([this, &conn]() {
		_pool->returnConnection(std::move(conn));
		});

	try
	{
		// 准备SQL语句
		std::unique_ptr<sql::PreparedStatement> pstmt(conn->_conn->prepareStatement("INSERT INTO friend_apply "
			"(from_uid, to_uid) values (?,?) ON DUPLICATE KEY UPDATE from_uid = from_uid, to_uid = to_uid"));
		pstmt->setInt(1, from);
		pstmt->setInt(2, to);
		// 执行SQL语句
		int row_affected = pstmt->executeUpdate();
		return row_affected > 0;
	}
	catch (const sql::SQLException& e)
	{
		std::cerr << "SQLException: " << e.what();
		std::cerr << " (MySQL error code: " << e.getErrorCode();
		std::cerr << ", SQLState: " << e.getSQLState() << " )" << std::endl;
		return false;
	}
}

bool MysqlDAO::AuthFriendApply(const int& from, const int& to)
{
	auto conn = _pool->getConnection();
	if (conn == nullptr)
	{
		return false;
	}

	Defer defer([this, &conn]() {
		_pool->returnConnection(std::move(conn));
		});

	try
	{
		// 准备SQL语句
		std::unique_ptr<sql::PreparedStatement> pstmt(conn->_conn->prepareStatement("UPDATE friend_apply "
			"SET status = 1 WHERE from_uid = ? AND to_uid = ?"));
		pstmt->setInt(1, to);
		pstmt->setInt(2, from);
		// 执行SQL语句
		int row_affected = pstmt->executeUpdate();
		return row_affected > 0;
	}
	catch (const sql::SQLException& e)
	{
		std::cerr << "SQLException: " << e.what();
		std::cerr << " (MySQL error code: " << e.getErrorCode();
		std::cerr << ", SQLState: " << e.getSQLState() << " )" << std::endl;
		return false;
	}
}

/// <summary>
/// 在数据库中添加双向的好友关系记录
/// </summary>
bool MysqlDAO::AddFriend(const int& from, const int& to, std::string back_name)
{
	auto conn = _pool->getConnection();
	if (conn == nullptr)
	{
		return false;
	}

	Defer defer([this, &conn]() {
		_pool->returnConnection(std::move(conn));
		});

	try
	{
		conn->_conn->setAutoCommit(false);
		// 准备SQL语句
		std::unique_ptr<sql::PreparedStatement> pstmt(conn->_conn->prepareStatement("INSERT IGNORE INTO "
		"friend(self_id, friend_id, back) VALUES (?, ?, ?)"));
		pstmt->setInt(1, from);
		pstmt->setInt(2, to);
		pstmt->setString(3, back_name);
		// 执行SQL语句
		int row_affected = pstmt->executeUpdate();
		if (row_affected < 0)
		{
			conn->_conn->rollback();
			return false;
		}
		// 好友是双向的
		std::unique_ptr<sql::PreparedStatement> pstmt2(conn->_conn->prepareStatement("INSERT IGNORE INTO "
			"friend(self_id, friend_id, back) VALUES (?, ?, ?)"));
		pstmt2->setInt(1, to);
		pstmt2->setInt(2, from);
		pstmt2->setString(3, "");
		row_affected = pstmt2->executeUpdate();
		if (row_affected < 0)
		{
			conn->_conn->rollback();
			return false;
		}
		conn->_conn->commit();
		std::cout << "addfriend insert friends success" << std::endl;
		return true;
	}
	catch (const sql::SQLException& e)
	{
		std::cerr << "SQLException: " << e.what();
		std::cerr << " (MySQL error code: " << e.getErrorCode();
		std::cerr << ", SQLState: " << e.getSQLState() << " )" << std::endl;
		return false;
	}
}

/// <summary>
/// 从 MySQL 数据库中获取指定用户（touid）收到的好友申请列表
/// </summary>
/// <param name="touid"></param>
/// <param name="apply_list">传出参数</param>
/// <param name="begin">上次查询的最后一条记录的 id</param>
/// <param name="limit">每次查询返回的记录数量</param>
/// <returns></returns>
bool MysqlDAO::GetApplyList(int touid, std::vector<std::shared_ptr<ApplyInfo>>& apply_list, int begin, int limit)
{
	auto conn = _pool->getConnection();
	if (conn == nullptr)
	{
		return false;
	}

	Defer defer([this, &conn]() {
		_pool->returnConnection(std::move(conn));
		});

	try
	{
		// 准备查询SQL语句
		std::unique_ptr<sql::PreparedStatement> pstmt(
			conn->_conn->prepareStatement(
				"SELECT apply.from_uid, "
				"apply.status, user.name, user.nickname, user.gender "
				"FROM friend_apply as apply "
				"JOIN user ON apply.from_uid = user.uid "
				"WHERE apply.to_uid = ? AND apply.id > ? "
				"ORDER BY apply.id ASC LIMIT ?"
			)
		);
		pstmt->setInt(1, touid);
		pstmt->setInt(2, begin);
		pstmt->setInt(3, limit);
		// 执行查询
		std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
		// 遍历结果集
		while (res->next())
		{
			auto uid = res->getInt("from_uid");
			auto status = res->getInt("status");
			auto gender = res->getInt("gender");
			auto name = res->getString("name");
			auto nick = res->getString("nickname");
			apply_list.emplace_back(std::make_shared<ApplyInfo>(uid, gender, status, name, nick, "", "" ));
		}
		return true;
	}
	catch (const sql::SQLException& e)
	{
		std::cerr << "SQLException: " << e.what();
		std::cerr << " (MySQL error code: " << e.getErrorCode();
		std::cerr << ", SQLState: " << e.getSQLState() << " )" << std::endl;
		return false;
	}
}

bool MysqlDAO::GetFriendList(int self_id, std::vector<std::shared_ptr<UserInfo>>& user_info_list)
{
	auto conn = _pool->getConnection();
	if (conn == nullptr)
	{
		return false;
	}

	Defer defer([this, &conn]() {
		_pool->returnConnection(std::move(conn));
		});

	try
	{
		// 准备查询SQL语句
		std::unique_ptr<sql::PreparedStatement> pstmt(
			conn->_conn->prepareStatement("SELECT * FROM friend WHERE self_id = ?"));
		pstmt->setInt(1, self_id);
		// 执行查询
		std::unique_ptr<sql::ResultSet> res(pstmt->executeQuery());
		// 遍历结果集 
		while (res->next())
		{
			auto friend_id = res->getInt("friend_id");
			auto backname = res->getString("back");
			auto user_info = GetUser(friend_id);
			if (user_info == nullptr)
			{
				continue;
			}
			user_info->back = user_info->name;
			user_info_list.push_back(user_info);
		}
		return true;
	}
	catch (const sql::SQLException& e)
	{
		std::cerr << "SQLException: " << e.what();
		std::cerr << " (MySQL error code: " << e.getErrorCode();
		std::cerr << ", SQLState: " << e.getSQLState() << " )" << std::endl;
		return false;
	}
}
