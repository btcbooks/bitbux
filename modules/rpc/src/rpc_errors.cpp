#include "rpc_errors.h"

#include <stddef.h>

#include "wallet_wallet.h"

namespace {

class CRpcErrorName {
public:
    int m_code;
    const char* m_name;
};

const CRpcErrorName ERROR_NAMES[] = {
    { RPC_ERR_UNKNOWN_METHOD, "unknown method" },
    { RPC_ERR_BAD_ARGUMENTS, "bad arguments" },
    { RPC_ERR_AUTH, "authentication required or failed" },
    { RPC_ERR_ADDRESS_DENIED, "address not allowed" },
    { RPC_ERR_PURSE, "purse failure" },
    { RPC_ERR_FUNDS, "insufficient funds" },
    { RPC_ERR_PURSE_LOCKED, "purse locked" },
    { RPC_ERR_PASSPHRASE, "bad passphrase" },
    { RPC_ERR_NOT_FOUND, "not found" },
    { RPC_ERR_REJECTED, "rejected by the ledger rules" },
    { RPC_ERR_INTERNAL, "internal failure" },
    { RPC_ERR_SHUTTING_DOWN, "shutting down" }
};

const size_t ERROR_NAME_COUNT = sizeof(ERROR_NAMES) / sizeof(ERROR_NAMES[0]);

}

const char* RpcErrorName(int code)
{
    for (size_t i = 0; i < ERROR_NAME_COUNT; ++i) {
        if (ERROR_NAMES[i].m_code == code) {
            return ERROR_NAMES[i].m_name;
        }
    }
    return "unknown failure";
}

bool RpcIsKnownError(int code)
{
    for (size_t i = 0; i < ERROR_NAME_COUNT; ++i) {
        if (ERROR_NAMES[i].m_code == code) {
            return true;
        }
    }
    return false;
}

int RpcErrorFromWallet(int walletCode)
{
    switch (walletCode) {
    case WALLET_OK:
        return 0;
    case WALLET_ERR_FUNDS:
        return RPC_ERR_FUNDS;
    case WALLET_ERR_LOCKED:
        return RPC_ERR_PURSE_LOCKED;
    case WALLET_ERR_PASSPHRASE:
        return RPC_ERR_PASSPHRASE;
    case WALLET_ERR_REJECTED:
        return RPC_ERR_REJECTED;
    case WALLET_ERR_AMOUNT:
    case WALLET_ERR_SIGN:
    case WALLET_ERR_STORAGE:
    default:
        return RPC_ERR_PURSE;
    }
}
