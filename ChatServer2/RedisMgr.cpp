#include "RedisMgr.h"
#include "ConfigMgr.h"

RedisMgr::RedisMgr()
{
    auto& gCfgMgr = ConfigMgr::Inst();
    auto host = gCfgMgr["Redis"]["HOST"];
    auto port = gCfgMgr["Redis"]["PORT"];
    auto pwd = gCfgMgr["Redis"]["PASSWD"];
    // 初始化连接池
    this->_conn_pool.reset(new RedisConnPool(5, host.c_str(), atoi(port.c_str()), pwd.c_str()));
}

RedisMgr::~RedisMgr()
{
    this->Close();
}


// 从 Redis 中获取 key 所对应的 value (value是传出参数)
bool RedisMgr::Get(const std::string& key, std::string& value)
{
    // 从连接池中获取一个连接
    auto connect = this->_conn_pool->getConnection();
    if (connect == nullptr)
    {
        std::cout << "Failed to connect to Redis!\n";
        return false;
    }

    auto reply = (redisReply*)redisCommand(connect, "GET %s", key.c_str());
    // 如果返回NULL则说明执行失败
    if (reply == nullptr)
    {
        std::cout << "[ GET  " << key << " ] failed" << std::endl;
        freeReplyObject(reply);
        this->_conn_pool->returnConnection(connect);
        return false;
    }
    // 如果执行失败则释放连接
    if (reply->type != REDIS_REPLY_STRING)
    {
        std::cout << "[ GET  " << key << " ] failed" << std::endl;
        freeReplyObject(reply);
        this->_conn_pool->returnConnection(connect);
        return false;
    }
    // 执行成功，释放 redisCommand 执行后返回的 redisReply 所占用的内存
    value = reply->str;
    freeReplyObject(reply);
    std::cout << "Succeed to execute command [ GET " << key << "  ]" << std::endl;

    // 返还连接
    this->_conn_pool->returnConnection(connect);
    return true;
}

// 设置 Redis 中对应 key 的 value
bool RedisMgr::Set(const std::string& key, const std::string& value)
{
    // 从连接池中获取一个连接
    auto connect = this->_conn_pool->getConnection();
    if (connect == nullptr)
    {
        std::cout << "Failed to connect to Redis!\n";
        return false;
    }

    auto reply = (redisReply*)redisCommand(connect, "SET %s %s", key.c_str(), value.c_str());
    // 如果返回NULL则说明执行失败
    if (reply == nullptr)
    {
        std::cout << "Execut command [ SET " << key << "  " << value << " ] failure !" << std::endl;
        freeReplyObject(reply);
        this->_conn_pool->returnConnection(connect);
        return false;
    }
    // 如果执行失败则释放连接
    if (!(reply->type == REDIS_REPLY_STATUS && 
        (strcmp(reply->str, "OK") == 0 || strcmp(reply->str, "ok") == 0)))
    {
        std::cout << "Execut command [ SET " << key << "  " << value << " ] failure !" << std::endl;
        freeReplyObject(reply);
        this->_conn_pool->returnConnection(connect);
        return false;
    }
    // 执行成功，释放 redisCommand 执行后返回的 redisReply 所占用的内存
    freeReplyObject(reply);
    std::cout << "Execut command [ SET " << key << "  " << value << " ] success !" << std::endl;

    // 返还连接
    this->_conn_pool->returnConnection(connect);
    return true;
}

// 左侧 PUSH （头插法）
bool RedisMgr::LPush(const std::string& key, const std::string& value)
{
    // 从连接池中获取一个连接
    auto connect = this->_conn_pool->getConnection();
    if (connect == nullptr)
    {
        std::cout << "Failed to connect to Redis!\n";
        return false;
    }

    auto reply = (redisReply*)redisCommand(connect, "LPUSH %s %s", key.c_str(), value.c_str());

    if (NULL == reply)
    {
        std::cout << "Execut command [ LPUSH " << key << "  " << value << " ] failure ! " << std::endl;
        freeReplyObject(reply);
        this->_conn_pool->returnConnection(connect);
        return false;
    }

    if (reply->type != REDIS_REPLY_INTEGER || reply->integer <= 0) {
        std::cout << "Execut command [ LPUSH " << key << "  " << value << " ] failure ! " << std::endl;
        freeReplyObject(reply);
        this->_conn_pool->returnConnection(connect);
        return false;
    }

    std::cout << "Execut command [ LPUSH " << key << "  " << value << " ] success ! " << std::endl;
    freeReplyObject(reply);

    // 返还连接
    this->_conn_pool->returnConnection(connect);
    return true;
}

// 左侧 POP (value是传出参数)
bool RedisMgr::LPop(const std::string& key, std::string& value)
{
    // 从连接池中获取一个连接
    auto connect = this->_conn_pool->getConnection();
    if (connect == nullptr)
    {
        std::cout << "Failed to connect to Redis!\n";
        return false;
    }

    auto reply = (redisReply*)redisCommand(connect, "LPOP %s", key.c_str());

    if (reply == nullptr || reply->type == REDIS_REPLY_NIL)
    {
        std::cout << "Execut command [ LPOP " << key << " ] failure ! " << std::endl;
        freeReplyObject(reply);
        this->_conn_pool->returnConnection(connect);
        return false;
    }

    value = reply->str;
    std::cout << "Execut command [ LPOP " << key << " ] success ! " << std::endl;
    freeReplyObject(reply);

    // 返还连接
    this->_conn_pool->returnConnection(connect);
    return true;
}

// 右侧 PUSH （尾插法）
bool RedisMgr::RPush(const std::string& key, const std::string& value)
{
    // 从连接池中获取一个连接
    auto connect = this->_conn_pool->getConnection();
    if (connect == nullptr)
    {
        std::cout << "Failed to connect to Redis!\n";
        return false;
    }

    auto reply = (redisReply*)redisCommand(connect, "RPUSH %s %s", key.c_str(), value.c_str());

    if (NULL == reply)
    {
        std::cout << "Execut command [ RPUSH " << key << "  " << value << " ] failure ! " << std::endl;
        freeReplyObject(reply);
        this->_conn_pool->returnConnection(connect);
        return false;
    }

    if (reply->type != REDIS_REPLY_INTEGER || reply->integer <= 0) {
        std::cout << "Execut command [ RPUSH " << key << "  " << value << " ] failure ! " << std::endl;
        freeReplyObject(reply);
        this->_conn_pool->returnConnection(connect);
        return false;
    }

    std::cout << "Execut command [ RPUSH " << key << "  " << value << " ] success ! " << std::endl;
    freeReplyObject(reply);

    // 返还连接
    this->_conn_pool->returnConnection(connect);
    return true;
}

// 右侧 POP (value是传出参数)
bool RedisMgr::RPop(const std::string& key, std::string& value)
{
    // 从连接池中获取一个连接
    auto connect = this->_conn_pool->getConnection();
    if (connect == nullptr)
    {
        std::cout << "Failed to connect to Redis!\n";
        return false;
    }

    auto reply = (redisReply*)redisCommand(connect, "RPOP %s", key.c_str());

    if (reply == nullptr || reply->type == REDIS_REPLY_NIL)
    {
        std::cout << "Execut command [ RPOP " << key << " ] failure ! " << std::endl;
        freeReplyObject(reply);
        this->_conn_pool->returnConnection(connect);
        return false;
    }

    value = reply->str;
    std::cout << "Execut command [ RPOP " << key << " ] success ! " << std::endl;
    freeReplyObject(reply);

    // 返还连接
    this->_conn_pool->returnConnection(connect);
    return true;
}

bool RedisMgr::HSet(const std::string& key, const std::string& hkey, const std::string& value)
{
    // 从连接池中获取一个连接
    auto connect = this->_conn_pool->getConnection();
    if (connect == nullptr)
    {
        std::cout << "Failed to connect to Redis!\n";
        return false;
    }

    auto reply = (redisReply*)redisCommand(connect, "HSET %s %s %s",
        key.c_str(), hkey.c_str(), value.c_str());
    if (reply == nullptr || reply->type != REDIS_REPLY_INTEGER)
    {
        std::cout << "Execut command [ HSet " << key << "  " << hkey << "  " << value << " ] failure ! " 
            << std::endl;
        freeReplyObject(reply);
        this->_conn_pool->returnConnection(connect);
        return false;
    }
    std::cout << "Execut command [ HSet " << key << "  " << hkey << "  " << value << " ] success ! " 
        << std::endl;
    freeReplyObject(reply);

    // 返还连接
    this->_conn_pool->returnConnection(connect);
    return true;
}

bool RedisMgr::HSet(const char* key, const char* hkey, const char* hvalue, size_t hvaluelen)
{
    // 从连接池中获取一个连接
    auto connect = this->_conn_pool->getConnection();
    if (connect == nullptr)
    {
        std::cout << "Failed to connect to Redis!\n";
        return false;
    }

    const char* argv[4];
    size_t argvlen[4];
    argv[0] = "HSET";
    argvlen[0] = 4;
    argv[1] = key;
    argvlen[1] = strlen(key);
    argv[2] = hkey;
    argvlen[2] = strlen(hkey);
    argv[3] = hvalue;
    argvlen[3] = hvaluelen;
    auto reply = (redisReply*)redisCommandArgv(connect, 4, argv, argvlen);
    if (reply == nullptr || reply->type != REDIS_REPLY_INTEGER)
    {
        std::cout << "Execut command [ HSet " << key << "  " << hkey << "  " << hvalue << " ] failure ! " 
            << std::endl;
        freeReplyObject(reply);
        this->_conn_pool->returnConnection(connect);
        return false;
    }
    std::cout << "Execut command [ HSet " << key << "  " << hkey << "  " << hvalue << " ] success ! " 
        << std::endl;
    freeReplyObject(reply);

    // 返还连接
    this->_conn_pool->returnConnection(connect);
    return true;
}

std::string RedisMgr::HGet(const std::string& key, const std::string& hkey)
{
    // 从连接池中获取一个连接
    auto connect = this->_conn_pool->getConnection();
    if (connect == nullptr)
    {
        std::cout << "Failed to connect to Redis!\n";
        return "";
    }

    const char* argv[3];
    size_t argvlen[3];
    argv[0] = "HGET";
    argvlen[0] = 4;
    argv[1] = key.c_str();
    argvlen[1] = key.length();
    argv[2] = hkey.c_str();
    argvlen[2] = hkey.length();

    auto reply = (redisReply*)redisCommandArgv(connect, 3, argv, argvlen);
    if (reply == nullptr || reply->type == REDIS_REPLY_NIL)
    {
        freeReplyObject(reply);
        std::cout << "Execut command [ HGet " << key << " " << hkey << "  ] failure ! " << std::endl;
        this->_conn_pool->returnConnection(connect);
        return "";
    }

    std::string value = reply->str;
    freeReplyObject(reply);
    std::cout << "Execut command [ HGet " << key << " " << hkey << " ] success ! " << std::endl;

    // 返还连接
    this->_conn_pool->returnConnection(connect);
    return value;
}

// 删除某个键值对
bool RedisMgr::Del(const std::string& key)
{
    // 从连接池中获取一个连接
    auto connect = this->_conn_pool->getConnection();
    if (connect == nullptr)
    {
        std::cout << "Failed to connect to Redis!\n";
        return false;
    }

    auto reply = (redisReply*)redisCommand(connect, "DEL %s", key.c_str());
    if (reply == nullptr || reply->type != REDIS_REPLY_INTEGER)
    {
        std::cout << "Execut command [ Del " << key << " ] failure ! " << std::endl;
        freeReplyObject(reply);
        this->_conn_pool->returnConnection(connect);
        return false;
    }
    std::cout << "Execut command [ Del " << key << " ] success ! " << std::endl;
    freeReplyObject(reply);

    // 返还连接
    this->_conn_pool->returnConnection(connect);
    return true;
}

bool RedisMgr::HDel(const std::string& key, const std::string& field)
{
    auto connect = this->_conn_pool->getConnection();
    if (connect == nullptr)
    {
        std::cout << "Failed to connect to Redis!\n";
        return false;
    }

    Defer defer([&connect, this]() {
        _conn_pool->returnConnection(connect);
        });

    redisReply* reply = (redisReply*)redisCommand(connect, "HDEL %s %s", key.c_str(), field.c_str());
    if (reply == nullptr) {
        std::cerr << "HDEL command failed" << std::endl;
        return false;
    }

    bool success = false;
    if (reply->type == REDIS_REPLY_INTEGER) {
        success = reply->integer > 0;
    }
    freeReplyObject(reply);
    return success;
}

// 判断键值是否存在
bool RedisMgr::ExistsKey(const std::string& key)
{
    // 从连接池中获取一个连接
    auto connect = this->_conn_pool->getConnection();
    if (connect == nullptr)
    {
        std::cout << "Failed to connect to Redis!\n";
        return false;
    }

    auto reply = (redisReply*)redisCommand(connect, "exists %s", key.c_str());
    if (reply == nullptr || reply->type != REDIS_REPLY_INTEGER || reply->integer == 0)
    {
        std::cout << "Not Found [ Key " << key << " ]  ! " << std::endl;
        freeReplyObject(reply);
        this->_conn_pool->returnConnection(connect);
        return false;
    }
    std::cout << " Found [ Key " << key << " ] exists ! " << std::endl;
    freeReplyObject(reply);

    // 返还连接
    this->_conn_pool->returnConnection(connect);
    return true;
}

void RedisMgr::Close()
{
    this->_conn_pool->Close();
}



RedisConnPool::RedisConnPool(size_t poolsize, const char* host, int port, const char* passwd) :
    _poolsize(poolsize), _host(host), _port(port), _stop(false)
{
    for (size_t i = 0; i < _poolsize; ++i)
    {
        auto* context = redisConnect(host, port);
        // 连接失败或出错
        if (context == nullptr || context->err != 0)
        {
            if (context != nullptr)
                redisFree(context);
            continue;
        }

        auto* reply = (redisReply*)redisCommand(context, "AUTH %s", passwd);
        // 认证失败或出错
        if (reply == nullptr || reply->type == REDIS_REPLY_ERROR)
        {
            std::cout << "认证失败" << std::endl;
            freeReplyObject(reply);
            redisFree(context);
            continue;
        }
        freeReplyObject(reply);
        std::cout << "认证成功" << std::endl;
        this->_connections.push(context);
    }
}

RedisConnPool::~RedisConnPool()
{
    std::lock_guard<std::mutex> lock(this->_mutex);
    //this->Close();
    while (!this->_connections.empty())
    {
        auto* context = this->_connections.front();
        redisFree(context);
        this->_connections.pop();
    }
}

redisContext* RedisConnPool::getConnection()
{
    std::unique_lock<std::mutex> lock(this->_mutex);
    this->_cond.wait(lock, [this]() {
        if (this->_stop)
        {
            return true;
        }
        return !this->_connections.empty();
        });
    // 如果停止则直接返回空指针
    if (this->_stop)
    {
        return nullptr;
    }
    auto* context = this->_connections.front();
    this->_connections.pop();
    return context;
}

void RedisConnPool::returnConnection(redisContext* context)
{
    std::lock_guard<std::mutex> lock(this->_mutex);
    // 如果停止则直接返回
    if (this->_stop)
    {
        return;
    }
    this->_connections.push(context);
    this->_cond.notify_one();
}

void RedisConnPool::Close()
{
    this->_stop = true;
    // 通知所有挂起的线程
    this->_cond.notify_all();
}
