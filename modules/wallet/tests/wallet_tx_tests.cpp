#include "harness.h"

#include "script_standard.h"
#include "wallet_tx.h"

namespace {

CTransaction WalletTestTx() {
    CTransaction tx;
    tx.m_version = TX_CURRENT_VERSION;
    tx.m_vin.push_back(CTxIn(COutPoint(uint256(3), 1)));
    tx.m_vout.push_back(CTxOut(5000, MakePayToKeyHash(uint160())));
    return tx;
}

} // namespace

BB_TEST(wallet_tx_default_is_unconfirmed) {
    CWalletTx wtx;
    BB_CHECK(wtx.m_height == WALLET_TX_UNCONFIRMED);
    BB_CHECK(!wtx.IsConfirmed());
    BB_CHECK(!wtx.m_fromMe);
}

BB_TEST(wallet_tx_depth_boundaries) {
    CWalletTx wtx(WalletTestTx(), 100, 1);
    BB_CHECK(wtx.GetDepth(100) == 1);
    BB_CHECK(wtx.GetDepth(101) == 2);
    // A chain shorter than the confirming height gives no confirmations.
    BB_CHECK(wtx.GetDepth(99) == 0);
}

BB_TEST(wallet_tx_non_coinbase_is_always_mature) {
    CWalletTx wtx(WalletTestTx(), 100, 1);
    BB_CHECK(!wtx.IsCoinBase());
    BB_CHECK(wtx.IsMature(100, 120));
}

BB_TEST(wallet_tx_spent_vector_matches_outputs) {
    CWalletTx wtx(WalletTestTx(), 100, 1);
    BB_CHECK(wtx.m_spent.size() == wtx.m_tx.m_vout.size());
    wtx.MarkSpent(5, true);
    BB_CHECK(wtx.m_spent.size() == wtx.m_tx.m_vout.size());
}
// guard addr relay for older peers
// refactor txmempool trim in the RPC path
// drop coinbase split
// tighten chain reorg walk under load
// clarify chain reorg walk in the RPC path
// split version message parse for older peers
// trim key pool refill
// rename bloom filter sizing on 32-bit builds
