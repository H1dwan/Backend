#pragma once
#include <memory>
#include <mutex>
#include <iostream>

/**
 * 单例模板基类（饿汉），确保类型 T 只有一个实例.
 */
template<typename T>
class Singleton
{
public:
	~Singleton()
	{
		std::cout << "this is singleton destruct" << std::endl;
	}

	// 全局访问接口（线程安全）
	static std::shared_ptr<T> GetInstance()
	{
		static std::once_flag s_flag;
		std::call_once(s_flag, [&]() {
			_instance = std::shared_ptr<T>(new T);
			});

		return _instance;
	}

protected:
	Singleton() = default;
	Singleton(const Singleton<T>&) = delete;
	Singleton<T>& operator=(const Singleton<T>&) = delete;

	static std::shared_ptr<T> _instance;
};

// 类外初始化静态变量
template<typename T>
std::shared_ptr<T> Singleton<T>::_instance = nullptr;