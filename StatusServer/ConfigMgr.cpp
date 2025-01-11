#include "ConfigMgr.h"

// TODO:测试该函数
ConfigMgr::ConfigMgr()
{
	boost::filesystem::path cur_path = boost::filesystem::current_path();
	// boost的filesystem重载'/'使其用于路径拼接
	boost::filesystem::path config_path = cur_path / "config.ini";
	std::cout << "config path: " << config_path << std::endl;
	// 将config文件以property_tree的形式读出
	boost::property_tree::ptree pt;
	boost::property_tree::read_ini(config_path.string(), pt);
	// 遍历第一层，每个section
	for (const auto& section_pair : pt)
	{
		const std::string& section_name = section_pair.first;
		const boost::property_tree::ptree& section_tree = section_pair.second;
		// 遍历第二层，每个key value pair
		SectionInfo sectionInfo;
		for (const auto& kv_pair : section_tree)
		{
			const std::string& key = kv_pair.first;
			const std::string& value = kv_pair.second.get_value<std::string>();
			sectionInfo[key] = value;
		}
		_config_map[section_name] = sectionInfo;
	}
	// 打印解析后的config文件内容
	for (const auto& section_entry : _config_map) {
		const std::string& section_name = section_entry.first;
		SectionInfo section_config = section_entry.second;
		std::cout << "[" << section_name << "]" << std::endl;
		for (const auto& key_value_pair : section_config._section_data) {
			std::cout << key_value_pair.first << "=" << key_value_pair.second << std::endl;
		}
	}
}

// key是config文件中的section名
SectionInfo ConfigMgr::operator[](const std::string& key)
{
	if (_config_map.find(key) == _config_map.end())
	{
		return SectionInfo();
	}
	return _config_map[key];
}
