#pragma once

#include <vector>
#include <string>
#include <iostream>
#include <sstream> 

namespace utils
{
    /**
     * 根据指定分隔符切分输入字符串.
     *
     * \param input 待切分的字符串
     * \param delimiter 分隔符
     * \return 以 vector 返回切分好的字符串
     */
    inline std::vector<std::string> splitStrByDelimiter(const std::string& input, const char delimiter = ',')
    {
        std::vector<std::string> result; // 用于存储切分后的子字符串
        std::stringstream ss(input);     // 将输入字符串转换为字符串流
        std::string item;                // 用于存储每次读取的子字符串

        // 使用 std::getline 按逗号切分字符串
        while (std::getline(ss, item, delimiter)) {
            if (!item.empty()) {         // 检查是否为空字符串
                result.push_back(item);  // 将非空子字符串添加到结果中
            }
        }

        return result; // 返回切分后的结果
    }


    /**
     * 判断一个字符串是否由纯数字组成.
     * 
     * \param str   待判断的字符串
     * \return 
     */
    inline bool isDigits(const std::string& str) {
        return !str.empty() && std::all_of(str.begin(), str.end(), [](char c) {
            return std::isdigit(c);
            });
    }
}
