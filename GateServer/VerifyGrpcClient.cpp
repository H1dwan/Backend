#include "VerifyGrpcClient.h"
#include "ConfigMgr.h"

VerifyGrpcClient::VerifyGrpcClient()
{
    auto& gCfgmgr = ConfigMgr::Inst();
    std::string host = gCfgmgr["VarifyServer"]["HOST"];
    std::string port = gCfgmgr["VarifyServer"]["PORT"];
    // 初始化连接池
    _pool.reset(new GrpcConnPool<VarifyService>(5, host, port));
}

// 从 grpc 服务端（nodejs脚本）获取验证码
GetVarifyRsp VerifyGrpcClient::GetVarifyCode(std::string email)
{
    ClientContext context;
    GetVarifyRsp reply;
    GetVarifyReq request;

    request.set_email(email);
    auto stub = _pool->getConnection();
    Status status = stub->GetVarifyCode(&context, request, &reply);
    if (!status.ok())
    {
        _pool->returnConnection(std::move(stub));
        reply.set_error(ErrorCodes::RPC_FAILED);
        return reply;
    }
    _pool->returnConnection(std::move(stub));
    return reply;
}
