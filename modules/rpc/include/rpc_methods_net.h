#ifndef BITBUX_RPC_METHODS_NET_H
#define BITBUX_RPC_METHODS_NET_H

#include "rpc_parser.h"
#include "rpc_response.h"

void RpcGetConnectionCount(const CRpcRequest& request, CRpcResponse& response);

// getpeerinfo: one line per connected peer.
void RpcGetPeerInfo(const CRpcRequest& request, CRpcResponse& response);

// addnode <host:port>
void RpcAddNode(const CRpcRequest& request, CRpcResponse& response);

// rename socket timeouts
#endif
