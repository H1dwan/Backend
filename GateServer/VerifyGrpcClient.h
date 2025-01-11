#pragma once

#include <grpcpp/grpcpp.h>
#include "message.grpc.pb.h"
#include "const.h"
#include "GrpcConnPool.hpp"

using grpc::Channel;
using grpc::Status;
using grpc::ClientContext;

using message::GetVarifyReq;
using message::GetVarifyRsp;
using message::VarifyService;


class VerifyGrpcClient : public Singleton<VerifyGrpcClient>
{
	friend class Singleton<VerifyGrpcClient>;

public:
	GetVarifyRsp GetVarifyCode(std::string email);

private:
	VerifyGrpcClient();

private:
	std::unique_ptr<GrpcConnPool<VarifyService>> _pool;
};

