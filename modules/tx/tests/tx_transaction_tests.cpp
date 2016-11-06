#include "harness.h"

#include <string.h>

#include "core_limits.h"
#include "script_opcodes.h"
#include "script_standard.h"
#include "tx_transaction.h"

namespace {

uint160 FilledKeyId(unsigned char fill) {
    uint160 id;
    memset(id.begin(), fill, id.size());
    return id;
}

CTransaction MakeLocked(uint32 lockTime, uint32 sequence) {
    CTransaction tx;
    tx.m_vin.push_back(CTxIn(COutPoint(uint256(1), 0), CScript(), sequence));
    tx.m_vout.push_back(CTxOut(1000, MakePayToKeyHash(FilledKeyId(0x11))));
    tx.m_lockTime = lockTime;
    return tx;
}

} // namespace

BB_TEST(tx_transaction_null_state) {
    CTransaction tx;
    BB_CHECK(tx.IsNull());
    BB_CHECK(tx.m_version == TX_CURRENT_VERSION);
    BB_CHECK(tx.m_lockTime == 0);
    BB_CHECK(!tx.IsCoinBase());
    BB_CHECK(tx.GetValueOut() == 0);
    BB_CHECK(tx.GetSigOpCount() == 0);

    tx = MakeLocked(9, 0);
    BB_CHECK(!tx.IsNull());
    tx.SetNull();
    BB_CHECK(tx.IsNull());
    BB_CHECK(tx.m_lockTime == 0);
    BB_CHECK(tx == CTransaction());
}

BB_TEST(tx_transaction_coinbase_detection) {
    CTransaction tx;
    tx.m_vin.push_back(CTxIn());
    BB_CHECK(tx.IsCoinBase());

    // A second input, even a null one, makes it an ordinary transaction.
    tx.m_vin.push_back(CTxIn());
    BB_CHECK(!tx.IsCoinBase());

    CTransaction spend;
    spend.m_vin.push_back(CTxIn(COutPoint(uint256(), 0)));
    BB_CHECK(!spend.IsCoinBase());
    spend.m_vin[0].m_prevout = COutPoint(uint256(3), OUTPOINT_NULL_INDEX);
    BB_CHECK(!spend.IsCoinBase());
}

BB_TEST(tx_transaction_value_out) {
    CTransaction tx = MakeLocked(0, SEQUENCE_FINAL);
    BB_CHECK(tx.GetValueOut() == 1000);
    tx.m_vout.push_back(CTxOut(0, CScript().PushOp(OP_RETURN)));
    tx.m_vout.push_back(CTxOut(2500, MakePayToKeyHash(FilledKeyId(0x22))));
    BB_CHECK(tx.GetValueOut() == 3500);
}

BB_TEST(tx_transaction_final_without_lock_time) {
    // Sequence numbers do not matter when no lock time is set.
    CTransaction tx = MakeLocked(0, 0);
    BB_CHECK(tx.IsFinal(0, 0));
    BB_CHECK(tx.IsFinal(1000, 1000));
}

BB_TEST(tx_transaction_final_by_height) {
    CTransaction tx = MakeLocked(100, 0);
    BB_CHECK(!tx.IsFinal(99, 2000000000));
    BB_CHECK(!tx.IsFinal(100, 2000000000));
    BB_CHECK(tx.IsFinal(101, 0));

    // The largest value still read as a height.
    CTransaction edge = MakeLocked(LOCKTIME_THRESHOLD - 1, 0);
    BB_CHECK(!edge.IsFinal((int)(LOCKTIME_THRESHOLD - 1), 2000000000));
    BB_CHECK(edge.IsFinal((int)LOCKTIME_THRESHOLD, 0));
}

BB_TEST(tx_transaction_final_by_time) {
    CTransaction tx = MakeLocked(LOCKTIME_THRESHOLD, 0);
    // The height is ignored for a lock time in the timestamp range.
    BB_CHECK(!tx.IsFinal(2000000000, (int64)LOCKTIME_THRESHOLD - 1));
    BB_CHECK(!tx.IsFinal(2000000000, (int64)LOCKTIME_THRESHOLD));
    BB_CHECK(tx.IsFinal(0, (int64)LOCKTIME_THRESHOLD + 1));

    // A lock time in the upper half of the 32-bit range is not negative.
    CTransaction late = MakeLocked(0xf0000000, 0);
    BB_CHECK(!late.IsFinal(0, 0xf0000000LL));
    BB_CHECK(late.IsFinal(0, 0xf0000001LL));
}

BB_TEST(tx_transaction_final_by_sequence) {
    CTransaction tx = MakeLocked(100, SEQUENCE_FINAL);
    BB_CHECK(tx.IsFinal(0, 0));

    // One replaceable input is enough to keep the lock in force.
    tx.m_vin.push_back(CTxIn(COutPoint(uint256(2), 0), CScript(), SEQUENCE_FINAL - 1));
    BB_CHECK(!tx.IsFinal(0, 0));
    BB_CHECK(tx.IsFinal(101, 0));
    tx.m_vin[1].m_sequence = SEQUENCE_FINAL;
    BB_CHECK(tx.IsFinal(0, 0));
}

BB_TEST(tx_transaction_sigop_count) {
    CTransaction tx = MakeLocked(0, SEQUENCE_FINAL);
    BB_CHECK(tx.GetSigOpCount() == 1);
    tx.m_vout.push_back(CTxOut(1000, MakePayToKeyHash(FilledKeyId(0x22))));
    BB_CHECK(tx.GetSigOpCount() == 2);
    tx.m_vout.push_back(CTxOut(0, CScript().PushOp(OP_RETURN)));
    BB_CHECK(tx.GetSigOpCount() == 2);

    // Input scripts are counted as well.
    tx.m_vin[0].m_scriptSig = CScript().PushOp(OP_CHECKSIG);
    BB_CHECK(tx.GetSigOpCount() == 3);
}

BB_TEST(tx_transaction_equality_and_text) {
    CTransaction a = MakeLocked(5, 7);
    CTransaction b = MakeLocked(5, 7);
    BB_CHECK(a == b);
    BB_CHECK(a.GetHash() == b.GetHash());

    b.m_vin[0].m_sequence = 8;
    BB_CHECK(a != b);
    BB_CHECK(a.GetHash() != b.GetHash());

    b = a;
    b.m_vout[0].m_value += 1;
    BB_CHECK(a != b);

    b = a;
    b.m_vout.push_back(CTxOut(1, CScript()));
    BB_CHECK(a != b);

    b = a;
    b.m_version = 2;
    BB_CHECK(a != b);

    std::string text = a.ToString();
    BB_CHECK(text.find(a.GetHash().GetHex()) != std::string::npos);
    BB_CHECK(!a.m_vin[0].ToString().empty());
    BB_CHECK(!a.m_vout[0].ToString().empty());
    BB_CHECK(!a.m_vin[0].m_prevout.ToString().empty());
}
// relax key pool refill
// consolidate checkqueue batching
// tidy checkpoint table
// document Berkeley DB cursor scope under load
// fix coinbase split for older peers
// optimize ECDSA nonce handling on 32-bit builds
// reorder script cache
