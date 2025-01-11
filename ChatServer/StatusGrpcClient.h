/*****************************************************************//**
 * \file   StatusGrpcClient.h
 * \brief  
 * 
 * \author 11361
 * \date   December 2024
 *********************************************************************/
#pragma once
#include "const.h"
#include "ConfigMgr.h"
#include "GrpcConnPool.hpp"
#include "message.grpc.pb.h"

using grpc::Channel;
using grpc::Status;
using grpc::ClientContext;

using message::GetChatServerReq;
using message::GetChatServerRsp;
using message::LoginReq;
using message::LoginRsp;
using message::StatusService;

class StatusGrpcClient : public Singleton<StatusGrpcClient>
{
	friend class Singleton<StatusGrpcClient>;
public:
	~StatusGrpcClient();
	GetChatServerRsp GetChatServer(int uid);
	LoginRsp Login(int uid, std::string token);

private:
	StatusGrpcClient();

private:
	std::unique_ptr<GrpcConnPool<StatusService>> _pool;
};

