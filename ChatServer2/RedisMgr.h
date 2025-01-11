#pragma once
#include "const.h"

class RedisConnPool
{
public:
	RedisConnPool(size_t poolsize, const char* host, int port, const char* passwd);
	~RedisConnPool();
	redisContext* getConnection();
	void returnConnection(redisContext* context);
	void Close();

private:
	size_t _poolsize;
	const char* _host;
	int _port;
	std::atomic<bool> _stop;
	// 对连接池共享资源的操作必须互斥（加锁）
	std::queue<redisContext*> _connections;
	std::mutex _mutex;
	std::condition_variable _cond;
};

class RedisMgr : public Singleton<RedisMgr>,
	public std::enable_shared_from_this<RedisMgr>
{
	friend class Singleton<RedisMgr>;
public:
	~RedisMgr();
	bool Get(const std::string& key, std::string& value);
	bool Set(const std::string& key, const std::string& value);
	bool LPush(const std::string& key, const std::string& value);
	bool LPop(const std::string& key, std::string& value);
	bool RPush(const std::string& key, const std::string& value);
	bool RPop(const std::string& key, std::string& value);
	bool HSet(const std::string& key, const std::string& hkey, const std::string& value);
	bool HSet(const char* key, const char* hkey, const char* hvalue, size_t hvaluelen);
	std::string HGet(const std::string& key, const std::string& hkey);
	bool Del(const std::string& key);
	bool HDel(const std::string& key, const std::string& field);
	bool ExistsKey(const std::string& key);
	void Close();
private:
	RedisMgr();

private:
	std::unique_ptr<RedisConnPool> _conn_pool;
};
