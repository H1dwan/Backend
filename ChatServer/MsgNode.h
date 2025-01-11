/*****************************************************************//**
 * \file   MsgNode.h
 * \brief  将发送和接受字符串封装成节点
 * 
 * \author 11361
 * \date   December 2024
 *********************************************************************/
#pragma once
#include <string>
#include <cstdint>
#include <iostream>
#include "const.h"


// 消息节点基类
class MsgNode
{
public:
	MsgNode(uint16_t max_len) : _cur_len(0), _total_len(max_len)
	{
		_data = new char[_total_len + 1];
		// 表示字符串结束
		_data[_total_len] = '\0';
	}

	~MsgNode()
	{
		std::cout << "destruct MsgNode..." << std::endl;
		delete[] _data;
	}

	// 清楚节点中的数据
	void Clear()
	{
		::memset(_data, 0, _total_len);
		_cur_len = 0;
	}

	char* _data;			// 指向存储消息内容的字符数组
	uint16_t _cur_len;		// 当前消息的长度
	uint16_t _total_len;	// 消息的最大长度或总长度
};


// 接收消息节点
class RecvNode : public MsgNode
{
public:
	RecvNode(uint16_t max_len, uint16_t msg_id);
	uint16_t GetMsgID() const;

private:
	uint16_t _msg_id;
};


// 发送消息节点
class SendNode : public MsgNode
{
public:
	SendNode(const char* data, uint16_t max_len, uint16_t msg_id);

private:
	uint16_t _msg_id;
};
