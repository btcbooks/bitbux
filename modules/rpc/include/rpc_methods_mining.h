#ifndef BITBUX_RPC_METHODS_MINING_H
#define BITBUX_RPC_METHODS_MINING_H

#include "script_script.h"
#include "rpc_parser.h"
#include "rpc_response.h"

static const long long RPC_GENERATE_MAX_BLOCKS = 1000;

// Script paying the first key of the purse, creating a key when the purse
// has none. On failure the response is turned into the matching failure
// and false is returned.
bool RpcMiningScript(CScript& script, CRpcResponse& response);

// setgenerate <0|1> [threads]
void RpcSetGenerate(const CRpcRequest& request, CRpcResponse& response);
void RpcGetGenerate(const CRpcRequest& request, CRpcResponse& response);

// generate <count>: one block hash per line.
void RpcGenerate(const CRpcRequest& request, CRpcResponse& response);

// getmininginfo: blocks, difficulty, generate, threads, hashrate, pooled,
// accepted, rejected, fees_collected, templates.
void RpcGetMiningInfo(const CRpcRequest& request, CRpcResponse& response);

// document hd key derivation during reindex
// fix checkpoint table
// consolidate miner policy check
#endif
