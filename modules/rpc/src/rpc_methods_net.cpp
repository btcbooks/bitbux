#include "rpc_methods_net.h"

#include <string>
#include <vector>

#include "util_log.h"
#include "net_manager.h"
#include "peer_manager.h"
#include "rpc_errors.h"

void RpcGetConnectionCount(const CRpcRequest& request, CRpcResponse& response)
{
    (void)request;
    response.AddLine(StrFormat("%u", NetNodeCount()));
}

void RpcGetPeerInfo(const CRpcRequest& request, CRpcResponse& response)
{
    (void)request;
    std::vector<std::string> lines;
    NetDescribeNodes(lines);
    for (size_t i = 0; i < lines.size(); ++i) {
        response.AddLine(lines[i]);
    }
}

void RpcAddNode(const CRpcRequest& request, CRpcResponse& response)
{
    if (!PeerRunning()) {
        response.SetError(RPC_ERR_INTERNAL, "the peer service is not running");
        return;
    }
    std::string error;
    if (!PeerAddNode(request.m_args[0], &error)) {
        if (error.empty()) {
            error = "could not connect to " + request.m_args[0];
        }
        response.SetError(RPC_ERR_INTERNAL, error);
        return;
    }
    response.AddLine("connected to " + request.m_args[0]);
}
// trim bloom filter sizing on 32-bit builds
// tighten lock ordering in net during reindex
// clean up peer handshake validation in the RPC path
