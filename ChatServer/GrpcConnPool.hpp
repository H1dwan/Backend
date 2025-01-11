/*****************************************************************//**
 * \file   GrpcConnPool.hpp
 * \brief  Grpc 服务连接池的模板类，，用于管理 gRPC 连接池，提供连接的获取和
 *		   归还功能，并支持多线程安全操作。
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

	// 从池中取出一个连接
	ConnPtr getConnection()
	{
		std::unique_lock<std::mutex> lock(_mutex);

		_cond.wait(lock, [this]() {
			if (_stop)	// 如果服务停止，则直接返回
			{
				return true;
			}
			return !_connections.empty();	// 如果池子不为空，则直接返回；反之，则挂起阻塞
		});

		// 如果停止，直接返回空指针
		if (_stop)
		{
			return nullptr;
		}

		// 从池子中取出连接
		auto context = std::move(_connections.front());
		_connections.pop();
		return context;
	}

	// 归还一个连接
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
	std::atomic<bool> _stop;	// 服务是否停止
	std::size_t _poolsize;		// 池大小
		
	std::string _host;			// 对端的 ip 地址
	std::string _port;			// 对端的 端口号

	std::queue<std::unique_ptr<typename Service::Stub>> _connections;	// 连接池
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
		// 创建通道
		auto channel = grpc::CreateChannel(_host + ":" + _port, grpc::InsecureChannelCredentials());
		// 创建连接 stub
		_connections.push(Service::NewStub(channel));
	}
}

template<typename Service>
inline GrpcConnPool<Service>::~GrpcConnPool()
{
	std::lock_guard<std::mutex> lock(_mutex);
	Close();
	// 清空连接池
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
