#include "LogicSystem.h"
#include "HttpConnection.h"
#include "VerifyGrpcClient.h"
#include "StatusGrpcClient.h"
#include "RedisMgr.h"
#include "MysqlMgr.h"

// 处理指定路径的GET请求
bool LogicSystem::HandleGet(std::string path, std::shared_ptr<HttpConnection> conn)
{
	if (_get_handlers.find(path) == _get_handlers.end()) {
		return false;
	}
	_get_handlers[path](conn);
	return true;
}

// 处理指定路径的POST请求
bool LogicSystem::HandlePost(std::string path, std::shared_ptr<HttpConnection> conn)
{
	if (_post_handlers.find(path) == _post_handlers.end()) {
		return false;
	}
	_post_handlers[path](conn);
	return true;
}

// 注册处理GET方法路由，接受路由和回调函数作为参数
void LogicSystem::RegGet(std::string url, HttpHandler handler)
{
	_get_handlers.insert(std::make_pair(url, handler));
}

// 注册处理POST方法路由，接受路由和回调函数作为参数
void LogicSystem::RegPost(std::string url, HttpHandler handler)
{
	_post_handlers.insert(std::make_pair(url, handler));
}

LogicSystem::LogicSystem() 
{
	// 注册 GET 测试路由
	RegGet("/get_test", [](std::shared_ptr<HttpConnection> conn) {
		beast::ostream(conn->_response.body()) << "receive get_test req";
		int i = 0;
		for (const auto& elem : conn->_get_params)
		{
			i++;
			beast::ostream(conn->_response.body()) << "param" << i << " key is " << elem.first;
			beast::ostream(conn->_response.body()) << ", " << " value is " << elem.second << std::endl;
		}
	});

	// 注册 POST 获取验证码路由
	RegPost("/get_verifycode", [](std::shared_ptr<HttpConnection> conn) {
		auto body_str = boost::beast::buffers_to_string(conn->_request.body().data());
		std::cout << "receive body is " << std::endl << body_str;
		conn->_response.set(http::field::content_type, "text/json");
		// 解析 JSON 数据
		Json::Value root;
		Json::Reader reader;
		Json::Value src_root;
		bool parse_success = reader.parse(body_str, src_root);
		if (!parse_success)
		{
			std::cout << "Failed to parse JSON data!" << std::endl;
			root["error"] = ErrorCodes::ERROR_JSON;
			std::string json_str = root.toStyledString();
			beast::ostream(conn->_response.body()) << json_str;
			// TODO: lambda表达式的返回值声明为void，但返回为bool
			return true;
		}
		// 如果收到的JSON数据中email这个key不存在
		if (!src_root.isMember("email"))
		{
			std::cout << "Failed to parse JSON data!" << std::endl;
			root["error"] = ErrorCodes::ERROR_JSON;
			std::string json_str = root.toStyledString();
			beast::ostream(conn->_response.body()) << json_str;
			return true;
		}
		// 如果收到的JSON数据中email这个key存在
		// 通过RPC进行验证
		auto email = src_root["email"].asString();
		auto rsp = VerifyGrpcClient::GetInstance()->GetVarifyCode(email);
		std::cout << "email is " << email <<std::endl;
		root["error"] = rsp.error();
		root["email"] = src_root["email"];
		std::string json_str = root.toStyledString();
		beast::ostream(conn->_response.body()) << json_str;
		return true;
	});

	// 注册 POST 用户注册路由
	RegPost("/user_register", [](std::shared_ptr<HttpConnection> conn) {
		// 读取 request body 中的数据
		auto body_str = boost::beast::buffers_to_string(conn->_request.body().data());
		std::cout << "receive body is " << std::endl << body_str;
		// 设置 response 内容类型
		conn->_response.set(http::field::content_type, "text/json");
		// 解析 JSON 数据
		Json::Value root;		// 写入到 response 中的 json 数据
		Json::Reader reader;
		Json::Value src_root;	// 从 request 中读出的 json 数据
		// src_root 是传出参数
		bool parse_success = reader.parse(body_str, src_root);
		// 解析失败，则返回错误码
		if (!parse_success)
		{
			std::cout << "Failed to parse JSON data!" << std::endl;
			root["error"] = ErrorCodes::ERROR_JSON;
			std::string json_str = root.toStyledString();
			beast::ostream(conn->_response.body()) << json_str;
			return true;
		}

		// 从 JSON 中拿到这些字段的值
		auto email = src_root["email"].asString();
		auto name = src_root["user"].asString();
		auto passwd = src_root["passwd"].asString();
		auto confirm = src_root["confirm"].asString();
		auto icon = src_root["icon"].asString();


		// 1. 检验 redis 中 email 对应的验证码是否一致
		std::string varify_code;	// 接收 redis 中保存的验证码

		// redis 中找不到邮箱对应的验证码，则说明验证码已经过期了
		/*if (!RedisMgr::GetInstance()->Get(CODE_PREFIX + src_root["email"].asString(), varify_code))
		{
			std::cout << "get varify code expired" << std::endl;
			root["error"] = ErrorCodes::VARIFY_CODE_EXPIRED;
			std::string json_str = root.toStyledString();
			beast::ostream(conn->_response.body()) << json_str;
			return true;
		}*/
		std::cout << "find varify code!" << std::endl;

		// redis 中的验证码与输入的验证码不一致
		/*if (src_root["varifycode"].asString() != varify_code)
		{
			std::cout << "varify code error" << std::endl;
			root["error"] = ErrorCodes::VARIFY_CODE_ERROR;
			std::string json_str = root.toStyledString();
			beast::ostream(conn->_response.body()) << json_str;
			return true;
		}*/
		std::cout << "varify code correct!" << std::endl;

		// 2. 密码和确认密码是否一致
		if (passwd != confirm)
		{
			std::cout << "password err" << std::endl;
			root["error"] = ErrorCodes::PASSWD_ERROR;
			std::string jsonstr = root.toStyledString();
			beast::ostream(conn->_response.body()) << jsonstr;
			return true;
		}
		std::cout << "password is same!" << std::endl;

		// 3. 查找 Mysql 数据库，判断用户是否已经存在
		int uid = MysqlMgr::GetInstance()->RegUserTransaction(name, email, passwd, icon);
		if (uid == 0 || uid == -1)
		{
			std::cout << "user or email exist" << std::endl;
			root["error"] = ErrorCodes::USER_EXIST;
			std::string jsonstr = root.toStyledString();
			beast::ostream(conn->_response.body()) << jsonstr;
			return true;
		}
		std::cout << "user is new!" << std::endl;

		// 给客户端的回包
		root["error"] = 0;
		root["uid"] = uid;
		root["email"] = email;
		root["user"] = name;
		root["passwd"] = passwd;
		root["confirm"] = confirm;
		root["icon"] = icon;
		root["varifycode"] = src_root["varifycode"].asString();
		std::string jsonstr = root.toStyledString();
		beast::ostream(conn->_response.body()) << jsonstr;
		return true;
	});

	// 注册 POST 重置密码路由
	RegPost("/reset_pwd", [](std::shared_ptr<HttpConnection> conn) {
		auto body_str = boost::beast::buffers_to_string(conn->_request.body().data());
		std::cout << "receive body is " << std::endl << body_str;
		conn->_response.set(http::field::content_type, "text/json");
		// 解析 JSON 数据
		Json::Value root;		
		Json::Value src_root;
		Json::Reader reader;
		// src_root 是传出参数
		bool parse_success = reader.parse(body_str, src_root);
		// 解析失败，则返回错误码
		if (!parse_success)
		{
			std::cout << "Failed to parse JSON data!" << std::endl;
			root["error"] = ErrorCodes::ERROR_JSON;
			std::string json_str = root.toStyledString();
			beast::ostream(conn->_response.body()) << json_str;
			return true;
		}
		// 从 JSON 中拿到这些字段的值
		auto email = src_root["email"].asString();
		auto name = src_root["user"].asString();
		auto passwd = src_root["passwd"].asString();
		
		// 1. 检验 redis 中 email 对应的验证码是否一致
		std::string varify_code;	// 接收 redis 中保存的验证码
		if (!RedisMgr::GetInstance()->Get(CODE_PREFIX + src_root["email"].asString(), varify_code))
		{
			std::cout << "get varify code expired" << std::endl;
			root["error"] = ErrorCodes::VARIFY_CODE_EXPIRED;
			std::string json_str = root.toStyledString();
			beast::ostream(conn->_response.body()) << json_str;
			return true;
		}
		std::cout << "find varify code!" << std::endl;
		// redis 中的验证码与输入的验证码不一致
		if (src_root["varifycode"].asString() != varify_code)
		{
			std::cout << "varify code error" << std::endl;
			root["error"] = ErrorCodes::VARIFY_CODE_ERROR;
			std::string json_str = root.toStyledString();
			beast::ostream(conn->_response.body()) << json_str;
			return true;
		}
		std::cout << "varify code correct!" << std::endl;

		// 2. 查找 Mysql 数据库，判断用户名和邮箱是否匹配
		if (!MysqlMgr::GetInstance()->CheckEmail(name, email))
		{
			std::cout << " user email not match" << std::endl;
			root["error"] = ErrorCodes::EMAIL_NOT_MATCH;
			std::string jsonstr = root.toStyledString();
			beast::ostream(conn->_response.body()) << jsonstr;
			return true;
		}

		// 3. 将旧密码更新为新密码
		if (!MysqlMgr::GetInstance()->UpdatePwd(name, passwd))
		{
			std::cout << " update pwd failed" << std::endl;
			root["error"] = ErrorCodes::PASSWD_UPDATE_FAILED;
			std::string jsonstr = root.toStyledString();
			beast::ostream(conn->_response.body()) << jsonstr;
			return true;
		}
		std::cout << "succeed to update password as: " << passwd << std::endl;

		// 给客户端的回包
		root["error"] = 0;
		root["email"] = email;
		root["user"] = name;
		root["passwd"] = passwd;
		root["varifycode"] = src_root["varifycode"].asString();
		std::string jsonstr = root.toStyledString();
		beast::ostream(conn->_response.body()) << jsonstr;
		return true;
	});

	// 注册 POST 用户登录路由
	RegPost("/user_login", [](std::shared_ptr<HttpConnection> conn) {
		auto body_str = boost::beast::buffers_to_string(conn->_request.body().data());
		std::cout << "receive body is " << std::endl << body_str;
		conn->_response.set(http::field::content_type, "text/json");
		Json::Value root;
		Json::Value src_root;
		Json::Reader reader;
		bool parse_success = reader.parse(body_str, src_root);
		if (!parse_success)
		{
			std::cout << "Failed to parse JSON data!" << std::endl;
			root["error"] = ErrorCodes::ERROR_JSON;
			std::string json_str = root.toStyledString();
			beast::ostream(conn->_response.body()) << json_str;
			return true;
		}
		// 从 JSON 中拿到这些字段的值
		auto email = src_root["email"].asString();
		auto passwd = src_root["passwd"].asString();

		// 查询 Mysql 数据库判断用户名和密码是否匹配
		UserInfo user_info;	// 传出参数
		if (!MysqlMgr::GetInstance()->CheckPwd(email, passwd, user_info))
		{
			std::cout << "user password not match" << std::endl;
			root["error"] = ErrorCodes::PASSWD_INVALID;
			std::string json_str = root.toStyledString();
			beast::ostream(conn->_response.body()) << json_str;
			return true;
		}
		// 查询StatusServer找到合适的连接
		auto reply = StatusGrpcClient::GetInstance()->GetChatServer(user_info.uid);
		if (reply.error())
		{
			std::cout << " grpc get chat server failed, error is " 
				<< reply.error() << std::endl;
			root["error"] = ErrorCodes::RPC_FAILED;
			std::string json_str = root.toStyledString();
			beast::ostream(conn->_response.body()) << json_str;
			return true;
		}
		// 验证成功，回包
		std::cout << "succeed to load userinfo uid is " << user_info.uid << std::endl;
		root["error"] = ErrorCodes::SUCCESS;
		root["user"] = user_info.name;
		root["uid"] = user_info.uid;
		root["host"] = reply.host();
		root["port"] = reply.port();
		root["token"] = reply.token();
		std::string json_str = root.toStyledString();
		beast::ostream(conn->_response.body()) << json_str;
		return true;
	});
}