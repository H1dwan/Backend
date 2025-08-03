#pragma once
#include <boost/beast/http.hpp>
#include <boost/beast.hpp>
#include <boost/asio.hpp>
#include <boost/filesystem.hpp>
#include <boost/property_tree/ptree.hpp>
#include <boost/property_tree/ini_parser.hpp>

#include <memory>
#include <iostream>
#include <functional>
#include <map>
#include <unordered_map>
#include <queue>
#include <atomic>
#include <mutex>
#include <condition_variable>

#include <json/json.h>
#include <json/value.h>
#include <json/reader.h>

#include <hiredis.h>

#include "Singleton.hpp"

namespace beast = boost::beast;         // from <boost/beast.hpp>
namespace http = beast::http;           // from <boost/beast/http.hpp>
namespace net = boost::asio;            // from <boost/asio.hpp>
using tcp = boost::asio::ip::tcp;       // from <boost/asio/ip/tcp.hpp>


constexpr auto CODE_PREFIX = "le_code_";			// 验证码前缀
constexpr auto USER_TOKEN_PREFIX = "le_utoken_";	// 聊天 token 前缀
constexpr auto USER_IP_PREFIX = "le_uip_";
constexpr auto USER_BASE_INFO = "le_ubaseinfo_";	// 用户基础信息前缀
constexpr auto NAME_INFO = "le_nameinfo_";
constexpr auto LOGIN_COUNT = "le_login_count";		// 查询 redis 中 ChatServer 登录数量的键值


constexpr auto MAX_LENGTH = 1024 * 2;	// 
constexpr auto HEAD_TOTAL_LEN = 2;		// 头部总长度（tlv结构）
constexpr auto HEAD_ID_LEN = 2;			// 头部ID长度（type）
constexpr auto HEAD_DATA_LEN = 2;		// 头部数据长度（length）
constexpr auto MAX_RECVQUE = 10000;		// 接收队列最大长度
constexpr auto MAX_SENDQUE = 1000;		// 发送队列最大长度


// 错误码
enum ErrorCodes
{
	SUCCESS = 0,
	ERROR_JSON = 1001,				// JSON解析失败
	RPC_FAILED = 1002,				// RPC通信失败
	VARIFY_CODE_EXPIRED = 1003,		// 验证码过期
	VARIFY_CODE_ERROR = 1004,		// 验证码错误
	USER_EXIST = 1005,				// 用户已存在
	PASSWD_ERROR = 1006,			// 密码与确认密码不一致错误
	EMAIL_NOT_MATCH = 1007,			// 邮箱不匹配
	PASSWD_UPDATE_FAILED = 1008,	// 更新密码失败
	PASSWD_INVALID = 1009,			// 登录密码错误
	UID_INVALID = 1010,				// uid 非法
	TOKEN_INVALID = 1011,			// token 非法
};

enum MSG_IDS
{
	MSG_CHAT_LOGIN = 1005,				//用户登陆
	MSG_CHAT_LOGIN_RSP = 1006,			//用户登陆回包
	ID_SEARCH_USER_REQ = 1007,			//用户搜索请求
	ID_SEARCH_USER_RSP = 1008,			//搜索用户回包
	ID_ADD_FRIEND_REQ = 1009,			//申请添加好友请求
	ID_ADD_FRIEND_RSP = 1010,			//申请添加好友回复
	ID_NOTIFY_ADD_FRIEND_REQ = 1011,	//通知用户添加好友申请
	ID_AUTH_FRIEND_REQ = 1013,			//认证好友请求
	ID_AUTH_FRIEND_RSP = 1014,			//认证好友回复
	ID_NOTIFY_AUTH_FRIEND_REQ = 1015,	//通知用户认证好友申请
	ID_TEXT_CHAT_MSG_REQ = 1017,		//文本聊天信息请求
	ID_TEXT_CHAT_MSG_RSP = 1018,		//文本聊天信息回复
	ID_NOTIFY_TEXT_CHAT_MSG_REQ = 1019,	//通知用户文本聊天信息

	ID_TEST_SERVER = 1020,				//测试服务器
};

// Defer类
class Defer
{
public:
	// 接受一个lambda表达式或者函数指针
	Defer(std::function<void()> func) : _func(func) {};
	// 析构函数中执行传入的函数
	~Defer() {
		_func();
		std::cout << "defer auto recycled resource...\n";
	}
private:
	std::function<void()> _func;
};
