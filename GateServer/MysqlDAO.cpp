#include "MysqlDAO.h"
#include "ConfigMgr.h"
#include <jdbc/mysql_driver.h>
#include <jdbc/cppconn/prepared_statement.h>
#include <jdbc/cppconn/resultset.h>
#include <jdbc/cppconn/statement.h>
#include <jdbc/cppconn/exception.h>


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
	// TODO: DEBUG 改成引用会报错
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
	// TODO: 使用 defer 自动回收连接
	auto conn = this->_pool->getConnection();
	try
	{
		if (conn == nullptr)
		{
			std::cout << "can't get Mysql connection!" << std::endl;
			return -1;
		}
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
		if (conn) {
			this->_pool->returnConnection(std::move(conn));
		}
		std::cerr << "SQLException: " << e.what();
		std::cerr << " (MySQL error code: " << e.getErrorCode();
		std::cerr << ", SQLState: " << e.getSQLState() << " )" << std::endl;
		return -1;
	}
}

// TODO: 理解
int MysqlDAO::RegUserTransaction(const std::string& name, const std::string& email, const std::string& passwd, const std::string& icon)
{
	auto conn = this->_pool->getConnection();
	if (conn == nullptr)
	{
		std::cout << "can't get Mysql connection!" << std::endl;
		return false;
	}

	Defer defer([this, &conn]() {
		_pool->returnConnection(std::move(conn));
		});

	try
	{
		// 开始事务
		conn->_conn->setAutoCommit(false);

		std::unique_ptr<sql::PreparedStatement> pstmt_email(conn->_conn->prepareStatement("SELECT 1 FROM"
			" user WHERE email = ?"));
		pstmt_email->setString(1, email);
		std::unique_ptr<sql::ResultSet> res_email(pstmt_email->executeQuery());
		auto email_exist = res_email->next();
		if (email_exist) {
			conn->_conn->rollback();
			std::cout << "email " << email << " exist!";
			return 0;
		}

		std::unique_ptr<sql::PreparedStatement> pstmt_name(conn->_conn->prepareStatement("SELECT 1 FROM"
			" user WHERE name = ?"));
		pstmt_name->setString(1, name);
		std::unique_ptr<sql::ResultSet> res_name(pstmt_name->executeQuery());
		auto name_exist = res_name->next();
		if (name_exist) {
			conn->_conn->rollback();
			std::cout << "name " << name << " exist!";
			return 0;
		}

		std::unique_ptr<sql::PreparedStatement> pstmt_upid(conn->_conn->prepareStatement("UPDATE user_id SET"
			" id = id + 1"));
		pstmt_upid->executeUpdate();

		std::unique_ptr<sql::PreparedStatement> pstmt_uid(conn->_conn->prepareStatement("SELECT id FROM"
			" user_id"));
		std::unique_ptr<sql::ResultSet> res_uid(pstmt_uid->executeQuery());
		int newId = 0;
		if (res_uid->next()) {
			newId = res_uid->getInt("id");
		}
		else {
			std::cout << "select id from user_id failed" << std::endl;
			conn->_conn->rollback();
			return -1;
		}

		std::unique_ptr<sql::PreparedStatement> pstmt_insert(conn->_conn->prepareStatement("INSERT INTO user (uid, name, email, passwd, nickname, icon, description, back)"
			" VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
		pstmt_insert->setInt(1, newId);
		pstmt_insert->setString(2, name);
		pstmt_insert->setString(3, email);
		pstmt_insert->setString(4, passwd);
		pstmt_insert->setString(5, name);
		pstmt_insert->setString(6, icon);
		pstmt_insert->setString(7, "desc");
		pstmt_insert->setString(8, " back");
		pstmt_insert->executeUpdate();
		conn->_conn->commit();
		std::cout << "newuser insert into user success" << std::endl;
		return newId;
	}
	catch (const sql::SQLException& e)
	{
		// 如果发生错误，回滚事务
		if (conn) {
			conn->_conn->rollback();
		}
		std::cerr << "SQLException: " << e.what();
		std::cerr << " (MySQL error code: " << e.getErrorCode();
		std::cerr << ", SQLState: " << e.getSQLState() << " )" << std::endl;
		return -1;
	}
}

bool MysqlDAO::CheckEmail(const std::string& name, const std::string& email)
{
	auto conn = this->_pool->getConnection();
	try
	{
		if (conn == nullptr)
		{
			std::cout << "can't get Mysql connection!" << std::endl;
			return false;
		}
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
			if (email != res->getString("email"))
			{
				this->_pool->returnConnection(std::move(conn));
				return false;
			}
			this->_pool->returnConnection(std::move(conn));
			return true;
		}
	}
	catch (const sql::SQLException& e)
	{
		if (conn) {
			this->_pool->returnConnection(std::move(conn));
		}
		std::cerr << "SQLException: " << e.what();
		std::cerr << " (MySQL error code: " << e.getErrorCode();
		std::cerr << ", SQLState: " << e.getSQLState() << " )" << std::endl;
		return false;
	}
}

bool MysqlDAO::UpdatePwd(const std::string& name, const std::string& new_pwd)
{
	auto conn = this->_pool->getConnection();
	try
	{
		if (conn == nullptr)
		{
			std::cout << "can't get Mysql connection!" << std::endl;
			return false;
		}
		// 准备更新语句（根据用户名更新密码）
		std::unique_ptr<sql::PreparedStatement> pstmt(conn->_conn->prepareStatement("UPDATE user SET passwd = ?"
			" WHERE name = ?"));
		// 绑定参数
		pstmt->setString(1, new_pwd);
		pstmt->setString(2, name);
		// 执行更新
		int update_cnt = pstmt->executeUpdate();
		std::cout << "Updated rows: " << update_cnt << std::endl;
		if (update_cnt == 0)
		{
			this->_pool->returnConnection(std::move(conn));
			return false;
		}
		this->_pool->returnConnection(std::move(conn));
		return true;
	}
	catch (const sql::SQLException& e)
	{
		if (conn) {
			this->_pool->returnConnection(std::move(conn));
		}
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
