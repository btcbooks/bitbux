#include "harness.h"

#include <set>
#include <string>

#include "wallet_wallet.h"
#include "rpc_errors.h"

BB_TEST(rpc_errors_codes_are_the_documented_ones)
{
    BB_CHECK(RPC_ERR_UNKNOWN_METHOD == 1);
    BB_CHECK(RPC_ERR_BAD_ARGUMENTS == 2);
    BB_CHECK(RPC_ERR_AUTH == 3);
    BB_CHECK(RPC_ERR_ADDRESS_DENIED == 4);
    BB_CHECK(RPC_ERR_PURSE == 10);
    BB_CHECK(RPC_ERR_FUNDS == 11);
    BB_CHECK(RPC_ERR_PURSE_LOCKED == 12);
    BB_CHECK(RPC_ERR_PASSPHRASE == 13);
    BB_CHECK(RPC_ERR_NOT_FOUND == 20);
    BB_CHECK(RPC_ERR_REJECTED == 21);
    BB_CHECK(RPC_ERR_INTERNAL == 30);
    BB_CHECK(RPC_ERR_SHUTTING_DOWN == 31);
}

BB_TEST(rpc_errors_names)
{
    static const int CODES[] = { 1, 2, 3, 4, 10, 11, 12, 13, 20, 21, 30, 31 };
    std::set<std::string> names;
    for (size_t i = 0; i < sizeof(CODES) / sizeof(CODES[0]); ++i) {
        BB_CHECK(RpcIsKnownError(CODES[i]));
        std::string name = RpcErrorName(CODES[i]);
        BB_CHECK(!name.empty());
        BB_CHECK(name != "unknown failure");
        // Every code has its own description.
        BB_CHECK(names.insert(name).second);
    }
    BB_CHECK_EQUAL_STR(RpcErrorName(RPC_ERR_FUNDS), "insufficient funds");

    BB_CHECK(!RpcIsKnownError(0));
    BB_CHECK(!RpcIsKnownError(5));
    BB_CHECK(!RpcIsKnownError(-1));
    BB_CHECK(!RpcIsKnownError(32));
    BB_CHECK_EQUAL_STR(RpcErrorName(0), "unknown failure");
    BB_CHECK_EQUAL_STR(RpcErrorName(999), "unknown failure");
}

BB_TEST(rpc_errors_from_purse_codes)
{
    BB_CHECK(RpcErrorFromWallet(WALLET_OK) == 0);
    BB_CHECK(RpcErrorFromWallet(WALLET_ERR_AMOUNT) == RPC_ERR_PURSE);
    BB_CHECK(RpcErrorFromWallet(WALLET_ERR_FUNDS) == RPC_ERR_FUNDS);
    BB_CHECK(RpcErrorFromWallet(WALLET_ERR_LOCKED) == RPC_ERR_PURSE_LOCKED);
    BB_CHECK(RpcErrorFromWallet(WALLET_ERR_SIGN) == RPC_ERR_PURSE);
    BB_CHECK(RpcErrorFromWallet(WALLET_ERR_REJECTED) == RPC_ERR_REJECTED);
    BB_CHECK(RpcErrorFromWallet(WALLET_ERR_STORAGE) == RPC_ERR_PURSE);
    BB_CHECK(RpcErrorFromWallet(WALLET_ERR_PASSPHRASE) == RPC_ERR_PASSPHRASE);
    // A code outside the list is still reported as a purse failure.
    BB_CHECK(RpcErrorFromWallet(1000) == RPC_ERR_PURSE);
    BB_CHECK(RpcErrorFromWallet(-1) == RPC_ERR_PURSE);
}
// fix descriptor parse
// harden fee estimation sample
// harden shutdown sequence for older peers
// fix Berkeley DB cursor scope on shutdown
// guard block index lookup
// simplify Base58Check round trip
