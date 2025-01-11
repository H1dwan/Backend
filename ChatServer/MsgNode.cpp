#include "MsgNode.h"

RecvNode::RecvNode(uint16_t max_len, uint16_t msg_id)
	: MsgNode(max_len), _msg_id(msg_id)
{
}

uint16_t RecvNode::GetMsgID() const
{
	return _msg_id;
}

/**
 * 封装要发送的消息为节点.
 * 
 * \param data		要发送的消息内容
 * \param max_len	消息的最大长度
 * \param msg_id	消息的标识符，用于区分不同类型的消息
 */
SendNode::SendNode(const char* data, uint16_t max_len, uint16_t msg_id)
	: MsgNode(max_len + HEAD_TOTAL_LEN), _msg_id(msg_id)
{
	//将 ID 和数据长度 LEN 转为网络字节序
	auto msg_id_net = boost::asio::detail::socket_ops::host_to_network_short(msg_id);
	auto max_len_net = boost::asio::detail::socket_ops::host_to_network_short(max_len);
	// 先发送 ID
	memcpy(_data, &msg_id_net, HEAD_ID_LEN);
	// 再发送数据长度 
	memcpy(_data + HEAD_ID_LEN, &max_len_net, HEAD_DATA_LEN);
	// 最后发送具体的数据消息
	memcpy(_data + HEAD_TOTAL_LEN, data, max_len);
}
