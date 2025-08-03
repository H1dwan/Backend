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


constexpr auto CODE_PREFIX = "le_code_";			// ��֤��ǰ׺
constexpr auto USER_TOKEN_PREFIX = "le_utoken_";	// ���� token ǰ׺
constexpr auto USER_IP_PREFIX = "le_uip_";
constexpr auto USER_BASE_INFO = "le_ubaseinfo_";	// �û�������Ϣǰ׺
constexpr auto NAME_INFO = "le_nameinfo_";
constexpr auto LOGIN_COUNT = "le_login_count";		// ��ѯ redis �� ChatServer ��¼�����ļ�ֵ


constexpr auto MAX_LENGTH = 1024 * 2;	// 
constexpr auto HEAD_TOTAL_LEN = 4;		// ͷ���ܳ��ȣ�tlv�ṹ��
constexpr auto HEAD_ID_LEN = 2;			// ͷ��ID���ȣ�type��
constexpr auto HEAD_DATA_LEN = 2;		// ͷ�����ݳ��ȣ�length�����ɱ�ʾ 64KB ������
constexpr auto MAX_RECVQUE = 10000;		// ���ն�����󳤶�
constexpr auto MAX_SENDQUE = 1000;		// ���Ͷ�����󳤶�


// ������
enum ErrorCodes
{
	SUCCESS = 0,
	ERROR_JSON = 1001,				// JSON����ʧ��
	RPC_FAILED = 1002,				// RPCͨ��ʧ��
	VARIFY_CODE_EXPIRED = 1003,		// ��֤�����
	VARIFY_CODE_ERROR = 1004,		// ��֤�����
	USER_EXIST = 1005,				// �û��Ѵ���
	PASSWD_ERROR = 1006,			// ������ȷ�����벻һ�´���
	EMAIL_NOT_MATCH = 1007,			// ���䲻ƥ��
	PASSWD_UPDATE_FAILED = 1008,	// ��������ʧ��
	PASSWD_INVALID = 1009,			// ��¼�������
	UID_INVALID = 1010,				// uid �Ƿ�
	TOKEN_INVALID = 1011,			// token �Ƿ�
};

enum MSG_IDS
{
	MSG_CHAT_LOGIN = 1005,				//�û���½
	MSG_CHAT_LOGIN_RSP = 1006,			//�û���½�ذ�
	ID_SEARCH_USER_REQ = 1007,			//�û���������
	ID_SEARCH_USER_RSP = 1008,			//�����û��ذ�
	ID_ADD_FRIEND_REQ = 1009,			//������Ӻ�������
	ID_ADD_FRIEND_RSP = 1010,			//������Ӻ��ѻظ�
	ID_NOTIFY_ADD_FRIEND_REQ = 1011,	//֪ͨ�û���Ӻ�������
	ID_AUTH_FRIEND_REQ = 1013,			//��֤��������
	ID_AUTH_FRIEND_RSP = 1014,			//��֤���ѻظ�
	ID_NOTIFY_AUTH_FRIEND_REQ = 1015,	//֪ͨ�û���֤��������
	ID_TEXT_CHAT_MSG_REQ = 1017,		//�ı�������Ϣ����
	ID_TEXT_CHAT_MSG_RSP = 1018,		//�ı�������Ϣ�ظ�
	ID_NOTIFY_TEXT_CHAT_MSG_REQ = 1019,	//֪ͨ�û��ı�������Ϣ
};

// Defer��
class Defer
{
public:
	// ����һ��lambda���ʽ���ߺ���ָ��
	Defer(std::function<void()> func) : _func(func) {};
	// ����������ִ�д���ĺ���
	~Defer() {
		_func();
		std::cout << "defer auto recycled resource...\n";
	}
private:
	std::function<void()> _func;
};
