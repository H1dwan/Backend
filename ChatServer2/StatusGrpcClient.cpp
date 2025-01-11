#include "StatusGrpcClient.h"


StatusGrpcClient::StatusGrpcClient()
{
    auto& gCfgmgr = ConfigMgr::Inst();
    std::string host = gCfgmgr["StatusServer"]["HOST"];
    std::string port = gCfgmgr["StatusServer"]["PORT"];
    // 初始化连接池
    _pool.reset(new GrpcConnPool<StatusService>(5, host, port));
}

StatusGrpcClient::~StatusGrpcClient()
{
}

GetChatServerRsp StatusGrpcClient::GetChatServer(int uid)
{
    ClientContext context;
    GetChatServerReq request;
    GetChatServerRsp reply;

    request.set_uid(uid);
    auto stub = this->_pool->getConnection();
    Status status = stub->GetChatServer(&context, request, &reply);
    Defer defer([this, &stub]() {
        this->_pool->returnConnection(std::move(stub));
       });
    if (!status.ok())
    {
        reply.set_error(ErrorCodes::RPC_FAILED);
    }
    return reply;
}

LoginRsp StatusGrpcClient::Login(int uid, std::string token)
{
    ClientContext context;
    LoginReq request;
    LoginRsp reply;

    request.set_uid(uid);
    request.set_token(token);
    auto stub = this->_pool->getConnection();
    Status status = stub->Login(&context, request, &reply);
    Defer defer([this, &stub]() {
        this->_pool->returnConnection(std::move(stub));
        });
    if (!status.ok())
    {
        reply.set_error(ErrorCodes::RPC_FAILED);
    }
    return reply;
}
