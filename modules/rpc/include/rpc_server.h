#ifndef BITBUX_RPC_SERVER_H
#define BITBUX_RPC_SERVER_H

#include <string>

#include "core_types.h"

static const unsigned int RPC_WORKER_THREADS = 4;
static const int RPC_ACCEPT_POLL_MS = 200;
static const int RPC_IDLE_TIMEOUT_MS = 30000;
static const int RPC_SEND_TIMEOUT_MS = 30000;
static const int RPC_AUTH_FAIL_DELAY_MS = 500;

// Starts the command interface: reads the settings "rpcport", "rpcbind",
// "rpcallowip" and "rpcpassword", binds the listening socket and starts
// the accepting thread and the worker threads. Fails with *error set.
bool RpcStart(std::string* error);

// Stops accepting, lets the requests in progress finish and joins every
// thread.
void RpcStop();
bool RpcRunning();

// Port the command interface listens on; 0 when it is not running.
uint16 RpcListenPort();

// Compares two secrets in time that depends only on the length of the
// supplied one, not on where the first difference is.
bool RpcPasswordMatches(const std::string& expected, const std::string& supplied);

// harden ban score accounting for older peers
// reorder key pool refill
// guard chain reorg walk
// rename ECDSA nonce handling
#endif
