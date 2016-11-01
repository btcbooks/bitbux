#include "harness.h"

#include <string>
#include <vector>

#include "core_amount.h"
#include "core_chain_params.h"
#include "core_limits.h"
#include "crypto_key.h"
#include "tx_fee.h"
#include "chain_accept.h"
#include "chain_listener.h"
#include "chain_mempool.h"
#include "chain_state.h"
#include "chain_test_util.h"

namespace {

// A ledger whose first coinbases are mature and owned by one key.
class CPoolFixture {
public:
    std::string m_dir;
    CKey m_key;
    CKey m_otherKey;
    CScript m_payTo;
    std::vector<CBlock> m_mined;
    bool m_ready;

    explicit CPoolFixture(const char* tag);
    ~CPoolFixture();

    const CTransaction& Coinbase(int height) const;
};

CPoolFixture::CPoolFixture(const char* tag)
    : m_dir(), m_key(), m_otherKey(), m_payTo(), m_mined(), m_ready(false) {
    m_dir = ChainTestOpenLedger(tag);
    m_key.MakeNewKey();
    m_otherKey.MakeNewKey();
    m_payTo = ChainTestKeyScript(m_key);

    // With `maturity` blocks on the chain the coinbase of block 1 can be
    // spent by a transaction entering the next block.
    const int maturity = Params().m_coinbaseMaturity;
    m_ready = ChainInitialized() && m_key.IsValid() && m_otherKey.IsValid() &&
              ChainTestMineBlocks(maturity, m_payTo, &m_mined) &&
              ChainHeight() == maturity && m_mined.size() == (size_t)maturity;
}

CPoolFixture::~CPoolFixture() {
    ChainTestCloseLedger(m_dir);
}

const CTransaction& CPoolFixture::Coinbase(int height) const {
    return m_mined[(size_t)height - 1].m_vtx[0];
}

} // namespace

BB_TEST(chain_mempool_empty_pool_answers) {
    // No ledger is open: the pool is empty and accepts nothing.
    BB_CHECK(MempoolSize() == 0);
    BB_CHECK(!MempoolContains(uint256((uint64)1)));
    CTransaction tx;
    BB_CHECK(!MempoolLookup(uint256((uint64)1), tx));
    int64 fee = 0;
    BB_CHECK(!MempoolGetFee(uint256((uint64)1), &fee));
    BB_CHECK(!MempoolIsSpent(COutPoint(uint256((uint64)1), 0)));
    std::vector<uint256> hashes;
    MempoolHashes(hashes);
    BB_CHECK(hashes.empty());
    std::vector<CTransaction> snapshot;
    MempoolSnapshot(snapshot);
    BB_CHECK(snapshot.empty());
    // Removing what is not there is harmless.
    MempoolRemove(uint256((uint64)1), true);
    MempoolClear();
    BB_CHECK(MempoolSize() == 0);

    bool missing = true;
    std::string reason;
    BB_CHECK(!AcceptToMemoryPool(tx, &missing, &reason));
    BB_CHECK(!missing);
    BB_CHECK(!reason.empty());
}

BB_TEST(chain_mempool_accepts_valid_spend) {
    CPoolFixture fx("chain_mempool_accept");
    BB_CHECK(fx.m_ready);
    if (fx.m_ready) {
        CChainTestRecorder recorder;
        RegisterChainListener(&recorder);

        CTransaction spend = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, fx.m_payTo, CHAIN_TEST_FEE);
        uint256 hash = spend.GetHash();
        bool missing = true;
        std::string reason;
        BB_CHECK(AcceptToMemoryPool(spend, &missing, &reason));
        BB_CHECK(!missing);
        BB_CHECK_EQUAL_STR(recorder.Joined(), "X");

        BB_CHECK(MempoolSize() == 1);
        BB_CHECK(MempoolContains(hash));
        CTransaction stored;
        BB_CHECK(MempoolLookup(hash, stored));
        BB_CHECK(stored == spend);
        int64 fee = 0;
        BB_CHECK(MempoolGetFee(hash, &fee));
        BB_CHECK(fee == CHAIN_TEST_FEE);
        int64 time = 0;
        BB_CHECK(MempoolGetTime(hash, &time));
        BB_CHECK(time > 0);
        BB_CHECK(MempoolIsSpent(COutPoint(fx.Coinbase(1).GetHash(), 0)));
        BB_CHECK(!MempoolIsSpent(COutPoint(fx.Coinbase(2).GetHash(), 0)));

        std::vector<uint256> hashes;
        MempoolHashes(hashes);
        BB_CHECK(hashes.size() == 1);
        if (hashes.size() == 1) {
            BB_CHECK(hashes[0] == hash);
        }
        std::vector<CTransaction> snapshot;
        MempoolSnapshot(snapshot);
        BB_CHECK(snapshot.size() == 1);

        // Unconfirmed transactions are found without a height.
        CTransaction found;
        int height = 0;
        BB_CHECK(FindTransaction(hash, found, &height));
        BB_CHECK(height == -1);

        // The same transaction twice is refused and announced only once.
        BB_CHECK(!AcceptToMemoryPool(spend, &missing, &reason));
        BB_CHECK(!missing);
        BB_CHECK(MempoolSize() == 1);
        BB_CHECK_EQUAL_STR(recorder.Joined(), "X");

        // A null pointer for the missing-inputs flag is allowed.
        BB_CHECK(!AcceptToMemoryPool(spend, NULL, NULL));

        UnregisterChainListener(&recorder);
    }
}

BB_TEST(chain_mempool_rejects_double_spend) {
    CPoolFixture fx("chain_mempool_double");
    BB_CHECK(fx.m_ready);
    if (fx.m_ready) {
        bool missing = false;
        std::string reason;
        CTransaction first = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, fx.m_payTo, CHAIN_TEST_FEE);
        CTransaction second = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, fx.m_payTo,
                                             2 * CHAIN_TEST_FEE);
        BB_CHECK(AcceptToMemoryPool(first, &missing, &reason));
        reason.clear();
        BB_CHECK(!AcceptToMemoryPool(second, &missing, &reason));
        BB_CHECK(!missing);
        BB_CHECK(!reason.empty());
        BB_CHECK(MempoolSize() == 1);
        BB_CHECK(MempoolContains(first.GetHash()));
        BB_CHECK(!MempoolContains(second.GetHash()));

        // Once the first one is gone the second one fits.
        MempoolRemove(first.GetHash(), false);
        BB_CHECK(MempoolSize() == 0);
        BB_CHECK(!MempoolIsSpent(COutPoint(fx.Coinbase(1).GetHash(), 0)));
        BB_CHECK(AcceptToMemoryPool(second, &missing, &reason));
        BB_CHECK(MempoolSize() == 1);
    }
}

BB_TEST(chain_mempool_fee_boundary) {
    CPoolFixture fx("chain_mempool_fee");
    BB_CHECK(fx.m_ready);
    if (fx.m_ready) {
        bool missing = false;
        std::string reason;

        // The minimum depends on the size, which does not change with the
        // amount of the output.
        CTransaction probe = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, fx.m_payTo, 0);
        int64 minFee = GetMinRelayFee(probe.GetSerializeSize());
        BB_CHECK(minFee > 0);

        BB_CHECK(!AcceptToMemoryPool(probe, &missing, &reason));
        BB_CHECK(!missing);
        BB_CHECK(!reason.empty());

        CTransaction below = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, fx.m_payTo, minFee - 1);
        BB_CHECK(!AcceptToMemoryPool(below, &missing, &reason));
        BB_CHECK(MempoolSize() == 0);

        CTransaction exact = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, fx.m_payTo, minFee);
        BB_CHECK(GetMinRelayFee(exact.GetSerializeSize()) == minFee);
        BB_CHECK(AcceptToMemoryPool(exact, &missing, &reason));
        int64 fee = 0;
        BB_CHECK(MempoolGetFee(exact.GetHash(), &fee));
        BB_CHECK(fee == minFee);
    }
}

BB_TEST(chain_mempool_rejects_invalid_transactions) {
    CPoolFixture fx("chain_mempool_invalid");
    BB_CHECK(fx.m_ready);
    if (fx.m_ready) {
        const int maturity = Params().m_coinbaseMaturity;
        bool missing = true;
        std::string reason;

        // A coinbase belongs in a block.
        CTransaction coinbase = ChainTestCoinbase(maturity + 1, 0, COIN, fx.m_payTo);
        BB_CHECK(!AcceptToMemoryPool(coinbase, &missing, &reason));
        BB_CHECK(!missing);

        // Unknown input transaction: the only case that sets the flag.
        CTransaction phantom = ChainTestCoinbase(1, 99, COIN, fx.m_payTo);
        CTransaction orphan = ChainTestSpend(fx.m_key, phantom, 0, fx.m_payTo, CHAIN_TEST_FEE);
        missing = false;
        BB_CHECK(!AcceptToMemoryPool(orphan, &missing, &reason));
        BB_CHECK(missing);

        // A coinbase that is one block short of maturity.
        CTransaction immature = ChainTestSpend(fx.m_key, fx.Coinbase(2), 0, fx.m_payTo,
                                               CHAIN_TEST_FEE);
        missing = true;
        BB_CHECK(!AcceptToMemoryPool(immature, &missing, &reason));
        BB_CHECK(!missing);

        // Signed by a key that does not own the output.
        CTransaction forged = ChainTestSpend(fx.m_otherKey, fx.Coinbase(1), 0, fx.m_payTo,
                                             CHAIN_TEST_FEE);
        missing = true;
        BB_CHECK(!AcceptToMemoryPool(forged, &missing, &reason));
        BB_CHECK(!missing);

        // An output index the spent transaction does not have.
        CTransaction outOfRange = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, fx.m_payTo,
                                                 CHAIN_TEST_FEE);
        outOfRange.m_vin[0].m_prevout.m_n = 1;
        BB_CHECK(ChainTestSignInput(fx.m_key, fx.Coinbase(1).m_vout[0].m_scriptPubKey,
                                    outOfRange, 0));
        missing = true;
        BB_CHECK(!AcceptToMemoryPool(outOfRange, &missing, &reason));
        BB_CHECK(!missing);

        // Not final: a lock time far ahead with a non-final sequence.
        CTransaction locked = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, fx.m_payTo,
                                             CHAIN_TEST_FEE);
        locked.m_lockTime = (uint32)(maturity + 100);
        locked.m_vin[0].m_sequence = 0;
        BB_CHECK(ChainTestSignInput(fx.m_key, fx.Coinbase(1).m_vout[0].m_scriptPubKey, locked, 0));
        missing = true;
        BB_CHECK(!AcceptToMemoryPool(locked, &missing, &reason));
        BB_CHECK(!missing);

        // Already confirmed transactions are not taken back.
        BB_CHECK(!AcceptToMemoryPool(fx.Coinbase(1), &missing, &reason));

        BB_CHECK(MempoolSize() == 0);

        // After one more block the immature spend has become acceptable.
        BB_CHECK(ChainTestExtendTip(0, fx.m_payTo, NULL));
        BB_CHECK(AcceptToMemoryPool(immature, &missing, &reason));
        BB_CHECK(MempoolSize() == 1);
    }
}

BB_TEST(chain_mempool_chains_of_unconfirmed) {
    CPoolFixture fx("chain_mempool_chain");
    BB_CHECK(fx.m_ready);
    if (fx.m_ready) {
        bool missing = false;
        std::string reason;
        CScript otherScript = ChainTestKeyScript(fx.m_otherKey);
        CTransaction first = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, otherScript, CHAIN_TEST_FEE);
        CTransaction second = ChainTestSpend(fx.m_otherKey, first, 0, fx.m_payTo, CHAIN_TEST_FEE);
        CTransaction third = ChainTestSpend(fx.m_key, second, 0, otherScript, CHAIN_TEST_FEE);

        // The child cannot enter before its parent.
        BB_CHECK(!AcceptToMemoryPool(second, &missing, &reason));
        BB_CHECK(missing);

        BB_CHECK(AcceptToMemoryPool(first, &missing, &reason));
        BB_CHECK(AcceptToMemoryPool(second, &missing, &reason));
        BB_CHECK(AcceptToMemoryPool(third, &missing, &reason));
        BB_CHECK(MempoolSize() == 3);
        BB_CHECK(MempoolIsSpent(COutPoint(first.GetHash(), 0)));
        BB_CHECK(MempoolIsSpent(COutPoint(second.GetHash(), 0)));
        BB_CHECK(!MempoolIsSpent(COutPoint(third.GetHash(), 0)));

        // Removing the middle one alone leaves the others in place.
        MempoolRemove(second.GetHash(), false);
        BB_CHECK(MempoolSize() == 2);
        BB_CHECK(MempoolContains(first.GetHash()));
        BB_CHECK(MempoolContains(third.GetHash()));
        BB_CHECK(!MempoolIsSpent(COutPoint(first.GetHash(), 0)));

        // Removing the dependents of the middle one takes the last one.
        MempoolRemoveDependents(second);
        BB_CHECK(MempoolSize() == 1);
        BB_CHECK(MempoolContains(first.GetHash()));

        // Recursive removal of the root takes the whole chain.
        BB_CHECK(AcceptToMemoryPool(second, &missing, &reason));
        BB_CHECK(AcceptToMemoryPool(third, &missing, &reason));
        BB_CHECK(MempoolSize() == 3);
        MempoolRemove(first.GetHash(), true);
        BB_CHECK(MempoolSize() == 0);
        BB_CHECK(!MempoolIsSpent(COutPoint(fx.Coinbase(1).GetHash(), 0)));

        // A conflict with a confirmed transaction removes the chain too.
        BB_CHECK(AcceptToMemoryPool(first, &missing, &reason));
        BB_CHECK(AcceptToMemoryPool(second, &missing, &reason));
        CTransaction rival = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, fx.m_payTo,
                                            2 * CHAIN_TEST_FEE);
        MempoolRemoveConflicts(rival);
        BB_CHECK(MempoolSize() == 0);

        // A transaction does not conflict with itself.
        BB_CHECK(AcceptToMemoryPool(first, &missing, &reason));
        MempoolRemoveConflicts(first);
        BB_CHECK(MempoolSize() == 1);

        MempoolClear();
        BB_CHECK(MempoolSize() == 0);
        BB_CHECK(!MempoolIsSpent(COutPoint(fx.Coinbase(1).GetHash(), 0)));
    }
}

BB_TEST(chain_mempool_cleared_when_mined) {
    CPoolFixture fx("chain_mempool_mined");
    BB_CHECK(fx.m_ready);
    if (fx.m_ready) {
        const int maturity = Params().m_coinbaseMaturity;
        bool missing = false;
        std::string reason;
        CScript otherScript = ChainTestKeyScript(fx.m_otherKey);
        CTransaction first = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, otherScript, CHAIN_TEST_FEE);
        CTransaction second = ChainTestSpend(fx.m_otherKey, first, 0, fx.m_payTo, CHAIN_TEST_FEE);
        BB_CHECK(AcceptToMemoryPool(first, &missing, &reason));
        BB_CHECK(AcceptToMemoryPool(second, &missing, &reason));
        BB_CHECK(MempoolSize() == 2);

        // A block confirms the parent only; the child stays and is now
        // backed by the index.
        std::vector<CTransaction> txs;
        txs.push_back(first);
        CBlock block = ChainTestBlockOn(ChainTip(), 0, fx.m_payTo, txs, CHAIN_TEST_FEE);
        int result = BLOCK_RESULT_ERROR;
        BB_CHECK(ProcessBlock(block, &result, &reason));
        BB_CHECK(result == BLOCK_RESULT_ACCEPTED);
        BB_CHECK(MempoolSize() == 1);
        BB_CHECK(!MempoolContains(first.GetHash()));
        BB_CHECK(MempoolContains(second.GetHash()));
        CTransaction found;
        int height = -1;
        BB_CHECK(FindTransaction(first.GetHash(), found, &height));
        BB_CHECK(height == maturity + 1);
        BB_CHECK(FindTransaction(second.GetHash(), found, &height));
        BB_CHECK(height == -1);

        // The next block confirms the child and the pool is empty.
        txs.clear();
        txs.push_back(second);
        block = ChainTestBlockOn(ChainTip(), 0, fx.m_payTo, txs, CHAIN_TEST_FEE);
        BB_CHECK(ProcessBlock(block, &result, &reason));
        BB_CHECK(MempoolSize() == 0);
        BB_CHECK(FindTransaction(second.GetHash(), found, &height));
        BB_CHECK(height == maturity + 2);
    }
}

BB_TEST(chain_mempool_conflict_removed_when_rival_is_mined) {
    CPoolFixture fx("chain_mempool_rival");
    BB_CHECK(fx.m_ready);
    if (fx.m_ready) {
        bool missing = false;
        std::string reason;
        CScript otherScript = ChainTestKeyScript(fx.m_otherKey);
        CTransaction pooled = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, otherScript, CHAIN_TEST_FEE);
        CTransaction child = ChainTestSpend(fx.m_otherKey, pooled, 0, fx.m_payTo, CHAIN_TEST_FEE);
        BB_CHECK(AcceptToMemoryPool(pooled, &missing, &reason));
        BB_CHECK(AcceptToMemoryPool(child, &missing, &reason));

        // A block spends the same coinbase with a transaction the pool has
        // never seen.
        CTransaction rival = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, fx.m_payTo,
                                            2 * CHAIN_TEST_FEE);
        std::vector<CTransaction> txs;
        txs.push_back(rival);
        CBlock block = ChainTestBlockOn(ChainTip(), 0, fx.m_payTo, txs, 2 * CHAIN_TEST_FEE);
        int result = BLOCK_RESULT_ERROR;
        BB_CHECK(ProcessBlock(block, &result, &reason));
        BB_CHECK(result == BLOCK_RESULT_ACCEPTED);

        // The pooled spend and its child can never confirm now.
        BB_CHECK(MempoolSize() == 0);
        BB_CHECK(!MempoolContains(pooled.GetHash()));
        BB_CHECK(!MempoolContains(child.GetHash()));

        // And the pooled one is refused if it is offered again.
        BB_CHECK(!AcceptToMemoryPool(pooled, &missing, &reason));
        BB_CHECK(!missing);
    }
}
// tighten tx relay filter
// rename txmempool trim
// trim descriptor parse for older peers
// document script interpreter stack
