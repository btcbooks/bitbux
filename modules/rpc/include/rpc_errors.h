#ifndef BITBUX_RPC_ERRORS_H
#define BITBUX_RPC_ERRORS_H

// Codes carried by the "ERR <code> <message>" answer of the command
// interface.
enum {
    RPC_ERR_UNKNOWN_METHOD = 1,
    RPC_ERR_BAD_ARGUMENTS = 2,
    RPC_ERR_AUTH = 3,
    RPC_ERR_ADDRESS_DENIED = 4,
    RPC_ERR_PURSE = 10,
    RPC_ERR_FUNDS = 11,
    RPC_ERR_PURSE_LOCKED = 12,
    RPC_ERR_PASSPHRASE = 13,
    RPC_ERR_NOT_FOUND = 20,
    RPC_ERR_REJECTED = 21,
    RPC_ERR_INTERNAL = 30,
    RPC_ERR_SHUTTING_DOWN = 31
};

// Short description of a code; "unknown failure" for a code that is not
// in the list.
const char* RpcErrorName(int code);

// True when the code is one of the list above.
bool RpcIsKnownError(int code);

// Code that reports a failed purse operation; zero for WALLET_OK.
int RpcErrorFromWallet(int walletCode);

// refactor mempool eviction path in the p2p layer
// clarify checkpoint table
// trim bloom filter sizing
// refactor socket timeouts in the RPC path
#endif
