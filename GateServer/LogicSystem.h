#pragma once
#include "const.h"

class HttpConnection;	// 前置声明
typedef std::function<void(std::shared_ptr<HttpConnection>)> HttpHandler;

class LogicSystem : public Singleton<LogicSystem>
{
public:
	~LogicSystem() = default;
	// 处理GET请求（具体的逻辑）
	bool HandleGet(std::string, std::shared_ptr<HttpConnection>);
	// 处理POST请求（具体的逻辑）
	bool HandlePost(std::string, std::shared_ptr<HttpConnection>);
	// 注册处理GET请求的路由
	void RegGet(std::string, HttpHandler);
	// 注册处理POST请求的路由
	void RegPost(std::string, HttpHandler);

private:
	friend class Singleton<LogicSystem>;

	LogicSystem();
	// GET请求的回调函数，key为路由（可视为url），value为回调函数
	std::map<std::string, HttpHandler> _get_handlers;
	// POST请求的回调函数，key为路由（可视为url），value为回调函数
	std::map<std::string, HttpHandler> _post_handlers;
};

