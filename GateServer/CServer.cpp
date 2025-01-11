#include "CServer.h"
#include "HttpConnection.h"
#include "AsioIOServicePool.h"

CServer::CServer(boost::asio::io_context& ioc, unsigned short port) : _ioc(ioc),
_acceptor(ioc, tcp::endpoint(tcp::v4(), port))
{
}

void CServer::Start()
{
	auto self = shared_from_this();
	// 从 IOService 池中取出一个 ioc 用于处理一个新的 Http 连接
	auto& ioc = AsioIOServicePool::GetInstance()->GetIOService();
	auto new_conn = std::make_shared<HttpConnection>(ioc);
	// 异步接受连接
	// beast::error_code不能使用引用传递，在异步操作调用时还不存在，它是在异步操作完成时才被创建的
	_acceptor.async_accept(new_conn->GetSocket(), [self, new_conn](beast::error_code ec) {
		try {
			// 出错则放弃该连接，继续监听其它连接
			if (ec) {
				self->Start();
				return;
			}
			// HttpConnection类运行
			new_conn->Start();
			// 继续监听
			self->Start();
		}
		catch (std::exception& exp) {
			std::cout << "exception is " << exp.what() << std::endl;
			self->Start();
		}
		});
}
