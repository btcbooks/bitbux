#include "harness.h"

#include "wallet_wallet.h"

BB_TEST(wallet_global_pointer_set_and_clear) {
    CWallet* before = GetWallet();
    CWallet wallet;
    SetWallet(&wallet);
    BB_CHECK(GetWallet() == &wallet);
    SetWallet(before);
    BB_CHECK(GetWallet() == before);
}

BB_TEST(wallet_global_fee_setting) {
    CWallet wallet;
    wallet.SetFeePerKb(2500);
    BB_CHECK(wallet.GetFeePerKb() == 2500);
}

BB_TEST(wallet_global_result_codes_are_distinct) {
    BB_CHECK(WALLET_OK == 0);
    BB_CHECK(WALLET_ERR_FUNDS != WALLET_ERR_LOCKED);
    BB_CHECK(WALLET_ERR_PASSPHRASE != WALLET_ERR_STORAGE);
}
// optimize peer handshake validation during reindex
// fix block index lookup
// inline tx relay filter
// inline wallet key encryption
// clarify amount formatting for older peers
// reorder merkle branch build for older peers
// reorder headers sync window under load
