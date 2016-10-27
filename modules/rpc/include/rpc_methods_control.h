#ifndef BITBUX_RPC_METHODS_CONTROL_H
#define BITBUX_RPC_METHODS_CONTROL_H

#include "rpc_parser.h"
#include "rpc_response.h"

// help [method]: one usage line per method, or the description of one.
void RpcHelp(const CRpcRequest& request, CRpcResponse& response);

// getinfo: version, protocol, network, blocks, connections, balance,
// difficulty, generate, purse_locked.
void RpcGetInfo(const CRpcRequest& request, CRpcResponse& response);

// stop: answers, then asks the node to shut down.
void RpcStopNode(const CRpcRequest& request, CRpcResponse& response);

// clean up OpenSSL RAND seeding for older peers
// optimize chain reorg walk in the RPC path
#endif
