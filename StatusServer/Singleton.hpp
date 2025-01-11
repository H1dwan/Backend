#pragma once

#include <memory>
#include <mutex>

/*
* 单例基类模板
*/
template <typename T>
class Singleton {
protected:
	Singleton() = default;
	Singleton(const Singleton<T>&) = delete;
	Singleton<T>& operator=(const Singleton<T>&) = delete;

	static std::shared_ptr<T> _instance;
public:
	static std::shared_ptr<T> GetInstance() {
		static std::once_flag flag;
		std::call_once(flag, [&]() {
			_instance = std::shared_ptr<T>(new T);
			});
		return _instance;
	}

	~Singleton() = default;
};

// 类外初始化静态变量（饿汉）
template<typename T>
std::shared_ptr<T> Singleton<T>::_instance = nullptr;