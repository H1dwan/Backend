/*****************************************************************//**
 * \file   GrpcConnPool.hpp
 * \brief  Grpc服务连接池的模板类
 * 
 * \author 11361
 * \date   December 2024
 *********************************************************************/
#pragma once
#include <grpcpp/grpcpp.h>
#include "const.h"


template<typename Service>
class GrpcConnPool
{
public:
	using ConnPtr = std::unique_ptr<typename Service::Stub>;

	GrpcConnPool(std::size_t poolsize, const std::string& host, const std::string& port);
	~GrpcConnPool();
	void Close();

	ConnPtr getConnection()
	{
		std::unique_lock<std::mutex> lock(_mutex);
		_cond.wait(lock, [this]() {
			if (_stop)
			{
				return true;
			}
			return !_connections.empty();
			});
		// 如果停止则直接返回空指针
		if (_stop)
		{
			return nullptr;
		}
		auto context = std::move(_connections.front());
		_connections.pop();
		return context;
	}

	void returnConnection(ConnPtr context)
	{
		std::lock_guard<std::mutex> lock(_mutex);
		if (_stop)
		{
			return;
		}
		_connections.push(std::move(context));
		_cond.notify_one();
	}

private:
	std::atomic<bool> _stop;
	std::size_t _poolsize;

	std::string _host;
	std::string _port;

	std::queue<std::unique_ptr<typename Service::Stub>> _connections;
	std::mutex _mutex;
	std::condition_variable _cond;
};

template<typename Service>
inline GrpcConnPool<Service>::GrpcConnPool(std::size_t poolsize, const std::string& host, const std::string& port)
	: _poolsize(poolsize), _host(host), _port(port), _stop(false)
{
	// 初始化连接池
	for (size_t i = 0; i < _poolsize; ++i)
	{
		auto channel = grpc::CreateChannel(_host + ":" + _port, grpc::InsecureChannelCredentials());
		_connections.push(Service::NewStub(channel));
	}
}

template<typename Service>
inline GrpcConnPool<Service>::~GrpcConnPool()
{
	std::lock_guard<std::mutex> lock(_mutex);
	Close();
	while (!_connections.empty())
	{
		_connections.pop();
	}
}

template<typename Service>
inline void GrpcConnPool<Service>::Close()
{
	_stop = true;
	// 唤醒所有挂起的线程，
	_cond.notify_all();
}
