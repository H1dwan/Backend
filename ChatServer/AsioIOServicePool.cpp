#include "AsioIOServicePool.h"
#include <iostream>

AsioIOServicePool::~AsioIOServicePool()
{
	Stop();
	std::cout << "AsioIOServicePool destruct" << std::endl;
}

boost::asio::io_context& AsioIOServicePool::GetIOService()
{
	auto& service = _ioServices[_nextIOService++];
	// 如果使用数已经达到最大，再调用该函数会有问题吗？
	// one thread one io_context
	// one io_context multi connections or sessions
	if (_nextIOService == _ioServices.size())
	{
		_nextIOService = 0;
	}
	return service;
}

void AsioIOServicePool::Stop()
{
	// 因为仅仅执行 work.reset 并不能让 iocontext 从 run 的状态中退出
	// 当 iocontext 已经绑定了读或写的监听事件后，还需要手动 stop 该服务
	for (auto& work : _works)
	{
		// 把服务先停止
		work->get_io_context().stop();
		// 释放当前管理的对象 iocontext ，并将 unique_ptr 置空
		work.reset();
	}
	// 回收线程资源
	for (auto& t : _threads)
	{
		t.join();
	}
}

AsioIOServicePool::AsioIOServicePool(std::size_t size) : _ioServices(size), _works(size), _nextIOService(0)
{
	// 将 work 和 ioservice 进行绑定，从而可以使得 ioservice 维持运行（即使没有挂起的handlers）
	for (std::size_t i = 0; i < size; ++i)
	{
		_works[i] = std::make_unique<Work>(_ioServices[i]);
	}

	// 遍历多个ioservice，创建多个线程，每个线程内部启动 ioservice
	for (std::size_t i = 0; i < size; ++i)
	{
		_threads.emplace_back([this, i]() {
			_ioServices[i].run();
			});
	}
}