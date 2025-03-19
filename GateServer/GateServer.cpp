#include "CServer.h"
#include "ConfigMgr.h"


int main()
{
	auto& gCfgMgr = ConfigMgr::Inst();

	try {
		unsigned short port = static_cast<unsigned short> (8080);
		// 创建IO上下文，1表示工作线程数量
		net::io_context ioc{ 1 };
		// 设置信号集（中断信号：用户中断、系统或其它进程中断）
		boost::asio::signal_set signals(ioc, SIGINT, SIGTERM);
		// 异步等待信号
		signals.async_wait([&ioc](const boost::system::error_code& ec, int signal_number) {
			if (ec) {
				return;
			}
			// 停止IO上下文，终止所有异步操作
			ioc.stop();
		});
		// 创建并启动服务器
		std::make_shared<CServer>(ioc, port)->Start();
		std::cout << "GateServer is listening on port: " << port << std::endl;
		// 运行IO上下文
		ioc.run();
	}
	catch (std::exception const& exp) {
		std::cerr << "Error: " << exp.what() << std::endl;
		return EXIT_FAILURE;
	}
}
