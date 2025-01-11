#pragma once
#include "const.h"

// SectionInfo管理cofig文件中的每一个节下的配置项（键值对形式）
struct SectionInfo
{
	std::map<std::string, std::string> _section_data;

	SectionInfo() = default;
	~SectionInfo() = default;

	SectionInfo(const SectionInfo& other)
	{
		_section_data = other._section_data;
	}

	SectionInfo& operator=(const SectionInfo& other)
	{
		if (this != &other)
		{
			_section_data = other._section_data;
		}
		return *this;
	}

	const std::string operator[](const std::string& key) const
	{
		auto iter = _section_data.find(key);
		if (iter == _section_data.end())
		{
			return "";
		}
		return iter->second;
	}

	std::string& operator[](const std::string& key)
	{
		
		return _section_data[key];
	}
};


// ConfigMgr管理cofig文件中的所有节和每个节内部的 SectionInfo
class ConfigMgr
{
public:
	~ConfigMgr() = default;

	// 单例模式（懒汉实现）
	static ConfigMgr& Inst()
	{
		// 局部静态变量的生命周期和进程同步
		static ConfigMgr cfg_mgr;
		return cfg_mgr;
	}

	// TODO: 回顾STL中的map源码
	SectionInfo operator[](const std::string& key);

private:
	ConfigMgr();

private:
	std::map<std::string, SectionInfo> _config_map;
};

