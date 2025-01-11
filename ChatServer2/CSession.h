/*****************************************************************//**
 * \file   CSession.h
 * \brief  每个客户端与 ChatServer 的连接被封装成一个 Session 用于管理数
 *		   据的读写交互
 * 
 * \author 11361
 * \date   December 2024
 *********************************************************************/
#pragma once
#include <boost/asio.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast.hpp>
#include <boost/uuid/uuid_io.hpp>
#include <boost/uuid/uuid_generators.hpp>
#include <queue>
#include <mutex>
#include <memory>
#include "const.h"
#include "MsgNode.h"

namespace beast = boost::beast;         // from <boost/beast.hpp>
namespace http = beast::http;           // from <boost/beast/http.hpp>
namespace net = boost::asio;            // from <boost/asio.hpp>
using tcp = boost::asio::ip::tcp;       // from <boost/asio/ip/tcp.hpp>

class CServer;
class LogicSystem;

class CSession : public std::enable_shared_from_this<CSession>
{
public:
	CSession(boost::asio::io_context& io_context, CServer* server);
	~CSession();

	void Start();
	void Close();

	tcp::socket& GetSocket();
	const std::string& GetSessionID();
	int GetUserUID() const;
	std::shared_ptr<CSession> GetSharedSelf();
	void SetUserUID(int uid);

	void AsyncReadHead();
	void AsyncReadBody(uint16_t total_len);
	void Send(std::string msg, uint16_t msg_id);
	void Send(const char* msg, uint16_t max_len, uint16_t msg_id);

private:
	using ReadCallbackHandler = std::function<void(const boost::system::error_code&, size_t)>;

	void _AsyncReadAll(size_t max_len, ReadCallbackHandler handler);
	void _AsyncReadSome(size_t read_len, size_t total_len, ReadCallbackHandler handler);
	void _HandleWrite(const boost::system::error_code& ec, std::shared_ptr<CSession> shared_self);

private:
	int _user_uid;
	std::string _session_id;	// 会话ID（随机生成的）
	tcp::socket _socket;
	CServer* _server;

	bool _b_closed;
	bool _b_head_parsed;

	char _data[MAX_LENGTH];	// 暂存收到数据的 buffer
	std::shared_ptr<MsgNode> _recv_head_node;	// 收到的头部结构
	std::shared_ptr<RecvNode> _recv_msg_node;	// 收到的消息结构

	std::queue<std::shared_ptr<SendNode>> _send_que;	// 用于管理发送数据的队列（保证数据发送的有序性）
	std::mutex _send_lock;
};


// 用于逻辑层处理的逻辑节点
class LogicNode
{
	friend class LogicSystem;
public:
	LogicNode(std::shared_ptr<CSession> session, std::shared_ptr<RecvNode> recv_node)
		: _session(session), _recv_node(recv_node) {}
private:
	std::shared_ptr<CSession> _session;
	std::shared_ptr<RecvNode> _recv_node;
};
