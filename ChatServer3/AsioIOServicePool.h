#pragma once
#include <vector>
#include <boost/asio.hpp>
#include "Singleton.hpp"

// IOContext池，利用 io_context 来管理多个 I/O 服务，并通过轮询方式分配服务
// one io_context per thread
class AsioIOServicePool : public Singleton<AsioIOServicePool>
{
	friend class Singleton<AsioIOServicePool>;
public:
	using IOService = boost::asio::io_context;
	using Work = boost::asio::io_context::work;
	using WorkPtr = std::unique_ptr<Work>;

	~AsioIOServicePool();
	AsioIOServicePool(const AsioIOServicePool&) = delete;
	AsioIOServicePool& operator=(const AsioIOServicePool&) = delete;

	// 使用 round-robin 的方式返回一个 io_service
	boost::asio::io_context& GetIOService();

	void Stop();

private:
	AsioIOServicePool(std::size_t size = std::thread::hardware_concurrency());
	
private:
	std::vector<IOService> _ioServices;
	std::vector<WorkPtr> _works;		// 防止无任务的 io_context 直接返回
	std::vector<std::thread> _threads;
	std::size_t _nextIOService;
};

