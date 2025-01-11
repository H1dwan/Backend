// StatusServer.cpp : 此文件包含 "main" 函数。程序执行将在此处开始并结束。
//
#include "const.h"
#include "ConfigMgr.h"
#include "StatusServiceImpl.h"

void RunServer();

int main()
{
    try
    {
        RunServer();
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error: " << e.what() << std::endl;
        return EXIT_FAILURE;
    }
    return 0;
}

// 启动一个 gRPC 服务器，监听指定的地址和端口，
// 并处理 SIGINT 和 SIGTERM 信号以优雅地关闭服务器
void RunServer()
{
    auto& cfg = ConfigMgr::Inst();
    std::string server_addr(cfg["StatusServer"]["HOST"] + ":" + 
        cfg["StatusServer"]["PORT"]);

    // 监听端口和添加服务
    StatusServiceImpl service;
    grpc::ServerBuilder builder;
    builder.AddListeningPort(server_addr, grpc::InsecureServerCredentials());
    builder.RegisterService(&service);

    // 构建并启动gRPC服务器
    std::unique_ptr<grpc::Server> server(builder.BuildAndStart());
    std::cout << "StatusServer listening on " << server_addr << std::endl;

    // 创建Boost.Asio的io_context
    boost::asio::io_context io_context;
    // 创建signal_set用于捕获SIGINT
    boost::asio::signal_set signals(io_context, SIGINT, SIGTERM);
    // 设置异步等待SIGINT信号
    signals.async_wait([&server](const boost::system::error_code& error, int signal_number) {
        if (!error) {
            std::cout << "Shutting down server..." << std::endl;
            server->Shutdown(); // 优雅地关闭服务器
        }
        });

    // 在单独的线程中运行io_context
    std::thread([&io_context]() { io_context.run(); }).detach();

    // 等待服务器关闭
    server->Wait();
    io_context.stop(); // 停止io_context
}
