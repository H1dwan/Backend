#include <iostream>
#include <string>
#include <boost/asio.hpp>
#include <grpcpp/grpcpp.h>
#include "CServer.h"
#include "ConfigMgr.h"
#include "RedisMgr.h"
#include "AsioIOServicePool.h"
#include "ChatServiceImpl.h"

int main()
{
	auto& cfg = ConfigMgr::Inst();
	auto server_name = cfg["SelfServer"]["NAME"];
	try
	{
		auto pool = AsioIOServicePool::GetInstance();

		// 将登录数设置为0
		RedisMgr::GetInstance()->HSet(LOGIN_COUNT, server_name, "0");

		// 定义一个 GrpcServer
		std::string server_address(cfg["SelfServer"]["HOST"] + ":" + cfg["SelfServer"]["RPCPort"]);
		ChatServiceImpl service;
		grpc::ServerBuilder builder;
		// 监听端口和添加服务
		builder.AddListeningPort(server_address, grpc::InsecureServerCredentials());
		builder.RegisterService(&service);
		// 构建并启动 gRPC 服务器
		std::unique_ptr<grpc::Server> grpc_server(builder.BuildAndStart());
		std::cout << "RPC Server listening on " << server_address << std::endl;
		// 单独启动一个线程处理 grpc 服务
		std::thread grpc_server_thread([&grpc_server]() {
			grpc_server->Wait();
			});

		// 捕获中断信号，优雅退出
		boost::asio::io_context io_contex;
		boost::asio::signal_set signals(io_contex, SIGINT, SIGTERM);
		signals.async_wait([&io_contex, pool, &grpc_server](auto, auto) {
			io_contex.stop();
			pool->Stop();
			grpc_server->Shutdown();
			std::cout << "service is terminate by signals..." << std::endl;
		});

		std::string port_str = cfg["SelfServer"]["PORT"];
		std::cout << "2---------------------";
		std::cout << cfg["SelfServer"]["NAME"];
		std::cout << "---------------------2\n";
		// 开启聊天服务器，指定 PORT
		CServer server(io_contex, stoi(port_str));
		io_contex.run();

		// 服务器下线，删除登录信息
		RedisMgr::GetInstance()->HDel(LOGIN_COUNT, server_name);
		// 回收线程
		grpc_server_thread.join();
	}
	catch (const std::exception& exp)
	{
		std::cerr << "Exception: " << exp.what() << std::endl;
	}
}
