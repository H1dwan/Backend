#include "LogicSystem.h"
#include "HttpConnection.h"
#include "VerifyGrpcClient.h"
#include "StatusGrpcClient.h"
#include "RedisMgr.h"
#include "MysqlMgr.h"

// ����ָ��·����GET����
bool LogicSystem::HandleGet(std::string path, std::shared_ptr<HttpConnection> conn)
{
	if (_get_handlers.find(path) == _get_handlers.end()) {
		return false;
	}
	_get_handlers[path](conn);
	return true;
}

// ����ָ��·����POST����
bool LogicSystem::HandlePost(std::string path, std::shared_ptr<HttpConnection> conn)
{
	if (_post_handlers.find(path) == _post_handlers.end()) {
		return false;
	}
	_post_handlers[path](conn);
	return true;
}

// ע�ᴦ��GET����·�ɣ�����·�ɺͻص�������Ϊ����
void LogicSystem::RegGet(std::string url, HttpHandler handler)
{
	_get_handlers.insert(std::make_pair(url, handler));
}

// ע�ᴦ��POST����·�ɣ�����·�ɺͻص�������Ϊ����
void LogicSystem::RegPost(std::string url, HttpHandler handler)
{
	_post_handlers.insert(std::make_pair(url, handler));
}

LogicSystem::LogicSystem() 
{
	// ע�� GET ����·��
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

	// ע�� POST ��ȡ��֤��·��
	RegPost("/get_verifycode", [](std::shared_ptr<HttpConnection> conn) {
		auto body_str = boost::beast::buffers_to_string(conn->_request.body().data());
		std::cout << "receive body is " << std::endl << body_str;
		conn->_response.set(http::field::content_type, "text/json");
		// ���� JSON ����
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
			// TODO: lambda���ʽ�ķ���ֵ����Ϊvoid��������Ϊbool
			return true;
		}
		// ����յ���JSON������email���key������
		if (!src_root.isMember("email"))
		{
			std::cout << "Failed to parse JSON data!" << std::endl;
			root["error"] = ErrorCodes::ERROR_JSON;
			std::string json_str = root.toStyledString();
			beast::ostream(conn->_response.body()) << json_str;
			return true;
		}
		// ����յ���JSON������email���key����
		// ͨ��RPC������֤
		auto email = src_root["email"].asString();
		auto rsp = VerifyGrpcClient::GetInstance()->GetVarifyCode(email);
		std::cout << "email is " << email <<std::endl;
		root["error"] = rsp.error();
		root["email"] = src_root["email"];
		std::string json_str = root.toStyledString();
		beast::ostream(conn->_response.body()) << json_str;
		return true;
	});

	// ע�� POST �û�ע��·��
	RegPost("/user_register", [](std::shared_ptr<HttpConnection> conn) {
		// ��ȡ request body �е�����
		auto body_str = boost::beast::buffers_to_string(conn->_request.body().data());
		std::cout << "receive body is " << std::endl << body_str;
		// ���� response ��������
		conn->_response.set(http::field::content_type, "text/json");
		// ���� JSON ����
		Json::Value root;		// д�뵽 response �е� json ����
		Json::Reader reader;
		Json::Value src_root;	// �� request �ж����� json ����
		// src_root �Ǵ�������
		bool parse_success = reader.parse(body_str, src_root);
		// ����ʧ�ܣ��򷵻ش�����
		if (!parse_success)
		{
			std::cout << "Failed to parse JSON data!" << std::endl;
			root["error"] = ErrorCodes::ERROR_JSON;
			std::string json_str = root.toStyledString();
			beast::ostream(conn->_response.body()) << json_str;
			return true;
		}

		// �� JSON ���õ���Щ�ֶε�ֵ
		auto email = src_root["email"].asString();
		auto name = src_root["user"].asString();
		auto passwd = src_root["passwd"].asString();
		auto confirm = src_root["confirm"].asString();
		auto icon = src_root["icon"].asString();


		// 1. ���� redis �� email ��Ӧ����֤���Ƿ�һ��
		std::string varify_code;	// ���� redis �б������֤��

		// redis ���Ҳ��������Ӧ����֤�룬��˵����֤���Ѿ�������
		/*if (!RedisMgr::GetInstance()->Get(CODE_PREFIX + src_root["email"].asString(), varify_code))
		{
			std::cout << "get varify code expired" << std::endl;
			root["error"] = ErrorCodes::VARIFY_CODE_EXPIRED;
			std::string json_str = root.toStyledString();
			beast::ostream(conn->_response.body()) << json_str;
			return true;
		}*/
		std::cout << "find varify code!" << std::endl;

		// redis �е���֤�����������֤�벻һ��
		/*if (src_root["varifycode"].asString() != varify_code)
		{
			std::cout << "varify code error" << std::endl;
			root["error"] = ErrorCodes::VARIFY_CODE_ERROR;
			std::string json_str = root.toStyledString();
			beast::ostream(conn->_response.body()) << json_str;
			return true;
		}*/
		std::cout << "varify code correct!" << std::endl;

		// 2. �����ȷ�������Ƿ�һ��
		if (passwd != confirm)
		{
			std::cout << "password err" << std::endl;
			root["error"] = ErrorCodes::PASSWD_ERROR;
			std::string jsonstr = root.toStyledString();
			beast::ostream(conn->_response.body()) << jsonstr;
			return true;
		}
		std::cout << "password is same!" << std::endl;

		// 3. ���� Mysql ���ݿ⣬�ж��û��Ƿ��Ѿ�����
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

		// ���ͻ��˵Ļذ�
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

	// ע�� POST ��������·��
	RegPost("/reset_pwd", [](std::shared_ptr<HttpConnection> conn) {
		auto body_str = boost::beast::buffers_to_string(conn->_request.body().data());
		std::cout << "receive body is " << std::endl << body_str;
		conn->_response.set(http::field::content_type, "text/json");
		// ���� JSON ����
		Json::Value root;		
		Json::Value src_root;
		Json::Reader reader;
		// src_root �Ǵ�������
		bool parse_success = reader.parse(body_str, src_root);
		// ����ʧ�ܣ��򷵻ش�����
		if (!parse_success)
		{
			std::cout << "Failed to parse JSON data!" << std::endl;
			root["error"] = ErrorCodes::ERROR_JSON;
			std::string json_str = root.toStyledString();
			beast::ostream(conn->_response.body()) << json_str;
			return true;
		}
		// �� JSON ���õ���Щ�ֶε�ֵ
		auto email = src_root["email"].asString();
		auto name = src_root["user"].asString();
		auto passwd = src_root["passwd"].asString();
		
		// 1. ���� redis �� email ��Ӧ����֤���Ƿ�һ��
		std::string varify_code;	// ���� redis �б������֤��
		if (!RedisMgr::GetInstance()->Get(CODE_PREFIX + src_root["email"].asString(), varify_code))
		{
			std::cout << "get varify code expired" << std::endl;
			root["error"] = ErrorCodes::VARIFY_CODE_EXPIRED;
			std::string json_str = root.toStyledString();
			beast::ostream(conn->_response.body()) << json_str;
			return true;
		}
		std::cout << "find varify code!" << std::endl;
		// redis �е���֤�����������֤�벻һ��
		if (src_root["varifycode"].asString() != varify_code)
		{
			std::cout << "varify code error" << std::endl;
			root["error"] = ErrorCodes::VARIFY_CODE_ERROR;
			std::string json_str = root.toStyledString();
			beast::ostream(conn->_response.body()) << json_str;
			return true;
		}
		std::cout << "varify code correct!" << std::endl;

		// 2. ���� Mysql ���ݿ⣬�ж��û����������Ƿ�ƥ��
		if (!MysqlMgr::GetInstance()->CheckEmail(name, email))
		{
			std::cout << " user email not match" << std::endl;
			root["error"] = ErrorCodes::EMAIL_NOT_MATCH;
			std::string jsonstr = root.toStyledString();
			beast::ostream(conn->_response.body()) << jsonstr;
			return true;
		}

		// 3. �����������Ϊ������
		if (!MysqlMgr::GetInstance()->UpdatePwd(name, passwd))
		{
			std::cout << " update pwd failed" << std::endl;
			root["error"] = ErrorCodes::PASSWD_UPDATE_FAILED;
			std::string jsonstr = root.toStyledString();
			beast::ostream(conn->_response.body()) << jsonstr;
			return true;
		}
		std::cout << "succeed to update password as: " << passwd << std::endl;

		// ���ͻ��˵Ļذ�
		root["error"] = 0;
		root["email"] = email;
		root["user"] = name;
		root["passwd"] = passwd;
		root["varifycode"] = src_root["varifycode"].asString();
		std::string jsonstr = root.toStyledString();
		beast::ostream(conn->_response.body()) << jsonstr;
		return true;
	});

	// ע�� POST �û���¼·��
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
		// �� JSON ���õ���Щ�ֶε�ֵ
		auto email = src_root["email"].asString();
		auto passwd = src_root["passwd"].asString();

		// ��ѯ Mysql ���ݿ��ж��û����������Ƿ�ƥ��
		UserInfo user_info;	// ��������
		if (!MysqlMgr::GetInstance()->CheckPwd(email, passwd, user_info))
		{
			std::cout << "user password not match" << std::endl;
			root["error"] = ErrorCodes::PASSWD_INVALID;
			std::string json_str = root.toStyledString();
			beast::ostream(conn->_response.body()) << json_str;
			return true;
		}
		// ��ѯStatusServer�ҵ����ʵ�����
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
		// ��֤�ɹ����ذ�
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