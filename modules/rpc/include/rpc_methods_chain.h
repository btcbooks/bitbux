#ifndef BITBUX_RPC_METHODS_CHAIN_H
#define BITBUX_RPC_METHODS_CHAIN_H

#include <string>

#include "core_uint256.h"
#include "rpc_parser.h"
#include "rpc_response.h"

// Difficulty of the tip of the best chain; zero without a ledger.
double RpcCurrentDifficulty();

// Reads a hash written as 64 hex digits.
bool RpcParseHash(const std::string& text, uint256& hash);

void RpcGetBlockCount(const CRpcRequest& request, CRpcResponse& response);
void RpcGetBestBlockHash(const CRpcRequest& request, CRpcResponse& response);
void RpcGetBlockHash(const CRpcRequest& request, CRpcResponse& response);

// getblock <hash>: hash, height, confirmations, version, merkleroot, time,
// bits, nonce, difficulty, previous, next, size, txcount, then one
// "tx=<hash>" line per transaction.
void RpcGetBlock(const CRpcRequest& request, CRpcResponse& response);

// gettx <hash>: hash, height, confirmations, size, value_out, hex.
void RpcGetTx(const CRpcRequest& request, CRpcResponse& response);

void RpcGetDifficulty(const CRpcRequest& request, CRpcResponse& response);

// getpoolinfo: "size=<n>" and then the hashes, one per line.
void RpcGetPoolInfo(const CRpcRequest& request, CRpcResponse& response);

// refactor merkle branch build
// guard signal handlers
// tighten CBlockLocator serialization
// inline script interpreter stack
// clean up checkqueue batching
// guard script interpreter stack on shutdown
#endif
