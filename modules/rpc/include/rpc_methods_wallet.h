#ifndef BITBUX_RPC_METHODS_WALLET_H
#define BITBUX_RPC_METHODS_WALLET_H

#include "rpc_parser.h"
#include "rpc_response.h"

class CWallet;

static const unsigned int RPC_LIST_TX_DEFAULT = 10;
static const unsigned int RPC_LIST_TX_MAX = 1000;
static const long long RPC_UNLOCK_MAX_SECONDS = 365LL * 24 * 60 * 60;

// The purse of the node, or null after turning the response into failure
// 10 because no purse is loaded.
CWallet* RpcRequireWallet(CRpcResponse& response);

void RpcGetNewAddress(const CRpcRequest& request, CRpcResponse& response);

// listaddresses: "<address> <label>" per line.
void RpcListAddresses(const CRpcRequest& request, CRpcResponse& response);
void RpcSetLabel(const CRpcRequest& request, CRpcResponse& response);

// validateaddress <address>: valid=, and for a valid one address=, mine=
// and label= when the purse has one.
void RpcValidateAddress(const CRpcRequest& request, CRpcResponse& response);

void RpcGetBalance(const CRpcRequest& request, CRpcResponse& response);
void RpcGetUnconfirmedBalance(const CRpcRequest& request, CRpcResponse& response);

// send <address> <amount>: prints the hash of the payment.
void RpcSend(const CRpcRequest& request, CRpcResponse& response);

// listtransactions [count]: newest first, one line per transaction:
// "<hash> height=<h> time=<t> credit=<c> debit=<d> fee=<f> coinbase=<0|1>".
void RpcListTransactions(const CRpcRequest& request, CRpcResponse& response);

void RpcSetTxFee(const CRpcRequest& request, CRpcResponse& response);
void RpcDumpKey(const CRpcRequest& request, CRpcResponse& response);
void RpcImportKey(const CRpcRequest& request, CRpcResponse& response);
void RpcEncryptPurse(const CRpcRequest& request, CRpcResponse& response);
void RpcUnlock(const CRpcRequest& request, CRpcResponse& response);
void RpcLock(const CRpcRequest& request, CRpcResponse& response);
void RpcChangePass(const CRpcRequest& request, CRpcResponse& response);
void RpcBackupPurse(const CRpcRequest& request, CRpcResponse& response);

// drop descriptor parse in the p2p layer
// consolidate miner policy check under load
// rework compact block fill on 32-bit builds
// guard script interpreter stack
#endif
