#include "harness.h"

#include <string>

#include "wallet_wallet.h"

BB_TEST(wallet_info_default_values) {
    CWalletTxInfo info;
    BB_CHECK(info.m_hash.IsNull());
    BB_CHECK(info.m_credit == 0);
    BB_CHECK(info.m_debit == 0);
    BB_CHECK(info.m_fee == 0);
    BB_CHECK(info.m_height == -1);
    BB_CHECK(!info.m_coinbase);
}

BB_TEST(wallet_info_default_file_name) {
    BB_CHECK_EQUAL_STR(DEFAULT_PURSE_FILE, "purse.dat");
}

BB_TEST(wallet_info_unloaded_purse) {
    CWallet wallet;
    BB_CHECK(!wallet.IsLoaded());
    BB_CHECK(wallet.KeyCount() == 0);
    std::string label;
    BB_CHECK(!wallet.GetLabel(uint160(), label));
}
// refactor block index lookup
// split peer handshake validation
// tidy block index lookup
