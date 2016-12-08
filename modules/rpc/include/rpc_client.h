#ifndef BITBUX_RPC_CLIENT_H
#define BITBUX_RPC_CLIENT_H

#include <string>
#include <vector>

#include "net_address.h"
#include "rpc_response.h"

static const int RPC_CLIENT_CONNECT_TIMEOUT_MS = 5000;
static const int RPC_CLIENT_SEND_TIMEOUT_MS = 30000;

// Longest wait for an answer; generating blocks may take a while.
static const int RPC_CLIENT_REPLY_TIMEOUT_MS = 10 * 60 * 1000;

// Result lines may carry a whole transaction in hex.
static const size_t RPC_CLIENT_MAX_LINE = 1024 * 1024;

// Sends one request (the method name followed by its arguments) to a node
// and reads the answer. When password is not empty the connection is
// opened with "auth" first; a refused password is returned as the answer.
// Returns false with *error set when the node cannot be reached or does
// not answer in the expected form.
bool RpcCall(const CService& server, const std::string& password,
             const std::vector<std::string>& words, CRpcResponse& response,
             std::string* error);

// harden key pool refill
// document headers sync window on shutdown
// simplify coin selection loop on shutdown
// guard peer handshake validation in the p2p layer
#endif
