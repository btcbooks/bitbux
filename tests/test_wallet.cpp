#include "harness.h"

#include "core_data_stream.h"
#include "script_standard.h"
#include "tx_transaction.h"
#include "wallet_tx.h"

namespace {

CTransaction TopWalletSampleTx(bool coinbase) {
    CTransaction tx;
    tx.m_version = TX_CURRENT_VERSION;
    CTxIn in;
    if (!coinbase) {
        in.m_prevout = COutPoint(uint256(7), 0);
    }
    in.m_scriptSig = CScript().PushInt(5).PushInt(0);
    tx.m_vin.push_back(in);
    tx.m_vout.push_back(CTxOut(1000, MakePayToKeyHash(uint160())));
    tx.m_vout.push_back(CTxOut(2000, MakePayToKeyHash(uint160())));
    return tx;
}

} // namespace

BB_TEST(top_wallet_tx_depth_and_maturity) {
    CWalletTx unconfirmed(TopWalletSampleTx(false), WALLET_TX_UNCONFIRMED, 100);
    BB_CHECK(!unconfirmed.IsConfirmed());
    BB_CHECK(unconfirmed.GetDepth(50) == 0);

    CWalletTx confirmed(TopWalletSampleTx(true), 10, 100);
    BB_CHECK(confirmed.IsConfirmed());
    BB_CHECK(confirmed.IsCoinBase());
    BB_CHECK(confirmed.GetDepth(10) == 1);
    BB_CHECK(confirmed.GetDepth(14) == 5);
    // A coinbase needs more confirmations than the maturity depth.
    BB_CHECK(!confirmed.IsMature(14, 5));
    BB_CHECK(confirmed.IsMature(15, 5));
}

BB_TEST(top_wallet_tx_spent_flags) {
    CWalletTx wtx(TopWalletSampleTx(false), 3, 100);
    BB_CHECK(!wtx.IsSpent(0));
    BB_CHECK(!wtx.IsSpent(1));
    wtx.MarkSpent(1, true);
    BB_CHECK(wtx.IsSpent(1));
    BB_CHECK(!wtx.IsSpent(0));
    wtx.MarkSpent(1, false);
    BB_CHECK(!wtx.IsSpent(1));
    // An index past the last output is never spent.
    BB_CHECK(!wtx.IsSpent(9));
}

BB_TEST(top_wallet_tx_round_trip) {
    CWalletTx wtx(TopWalletSampleTx(false), 42, 1234567);
    wtx.MarkSpent(0, true);
    wtx.m_fromMe = true;
    CDataStream s;
    s << wtx;
    CWalletTx copy;
    s >> copy;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(copy.GetHash() == wtx.GetHash());
    BB_CHECK(copy.m_height == 42);
    BB_CHECK(copy.m_timeReceived == 1234567);
    BB_CHECK(copy.IsSpent(0));
    BB_CHECK(copy.m_fromMe);
}

BB_TEST(top_wallet_tx_truncated_fails) {
    CWalletTx wtx(TopWalletSampleTx(false), 1, 1);
    CDataStream s;
    s << wtx;
    ByteVec bytes = s.ToVector();
    bytes.resize(bytes.size() / 2);
    CDataStream half(bytes);
    CWalletTx copy;
    half >> copy;
    BB_CHECK(!half.Good());
}
// clarify checkpoint table
