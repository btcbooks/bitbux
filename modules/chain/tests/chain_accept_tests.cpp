#include "harness.h"

#include <string>
#include <vector>

#include "core_amount.h"
#include "core_chain_params.h"
#include "core_limits.h"
#include "util_time.h"
#include "crypto_key.h"
#include "chain_accept.h"
#include "chain_contextual.h"
#include "chain_state.h"
#include "chain_test_util.h"

namespace {

// Work target that is valid on the regression network but harder than
// the one its rules ask for.
const uint32 HARDER_THAN_REQUIRED_BITS = 0x207ffffe;

// Orphans submitted beyond the capacity of the pool.
const unsigned int ORPHAN_OVERFLOW = 5;

// Seconds beyond the permitted clock lead used for a block that must be
// refused even if the clock moves a little during the test.
const uint32 FUTURE_MARGIN = 60;

// Parents that do not exist, for building orphans.
const uint64 UNKNOWN_PARENT_BASE = 1000;

// Submits a block and returns the result code.
int Submit(const CBlock& block, std::string* reason) {
    int result = BLOCK_RESULT_ERROR;
    bool accepted = ProcessBlock(block, &result, reason);
    BB_CHECK(accepted == (result == BLOCK_RESULT_ACCEPTED));
    return result;
}

// Opens a ledger and makes a key script to pay to.
class CAcceptFixture {
public:
    std::string m_dir;
    CKey m_key;
    CScript m_payTo;
    std::vector<CTransaction> m_noTxs;

    explicit CAcceptFixture(const char* tag);
    ~CAcceptFixture();

    bool Ready() const;
};

CAcceptFixture::CAcceptFixture(const char* tag) : m_dir(), m_key(), m_payTo(), m_noTxs() {
    m_dir = ChainTestOpenLedger(tag);
    m_key.MakeNewKey();
    m_payTo = ChainTestKeyScript(m_key);
}

CAcceptFixture::~CAcceptFixture() {
    ChainTestCloseLedger(m_dir);
}

bool CAcceptFixture::Ready() const {
    return ChainInitialized() && m_key.IsValid();
}

} // namespace

BB_TEST(chain_accept_extends_best_chain) {
    CAcceptFixture fx("chain_accept_extend");
    BB_CHECK(fx.Ready());
    if (fx.Ready()) {
        const CBlockIndex* genesis = ChainTip();
        std::string reason;
        for (int height = 1; height <= 3; ++height) {
            CBlock block = ChainTestBlockOn(ChainTip(), 0, fx.m_payTo, fx.m_noTxs, 0);
            BB_CHECK(Submit(block, &reason) == BLOCK_RESULT_ACCEPTED);
            BB_CHECK(ChainHeight() == height);
            const CBlockIndex* tip = ChainTip();
            BB_CHECK(tip->m_hash == block.GetHash());
            BB_CHECK(tip->m_height == height);
            BB_CHECK(tip->m_prev == ChainAt(height - 1));
            BB_CHECK(tip->m_prev->m_next == tip);
            BB_CHECK(tip->m_chainWork > tip->m_prev->m_chainWork);
            BB_CHECK(GetDepthInBestChain(height) == 1);
            BB_CHECK(GetDepthInBestChain(0) == height + 1);

            CBlock stored;
            BB_CHECK(ReadBlock(tip, stored));
            BB_CHECK(stored.GetHash() == block.GetHash());

            CTransaction found;
            int foundHeight = -1;
            BB_CHECK(FindTransaction(block.m_vtx[0].GetHash(), found, &foundHeight));
            BB_CHECK(foundHeight == height);
        }
        BB_CHECK(ChainAt(0) == genesis);
        BB_CHECK(BlockIndexCount() == 4);
    }
}

BB_TEST(chain_accept_duplicate_block) {
    CAcceptFixture fx("chain_accept_duplicate");
    BB_CHECK(fx.Ready());
    if (fx.Ready()) {
        std::string reason;
        CBlock block = ChainTestBlockOn(ChainTip(), 0, fx.m_payTo, fx.m_noTxs, 0);
        BB_CHECK(Submit(block, &reason) == BLOCK_RESULT_ACCEPTED);
        BB_CHECK(Submit(block, &reason) == BLOCK_RESULT_DUPLICATE);
        BB_CHECK(!reason.empty());
        BB_CHECK(ChainHeight() == 1);
        BB_CHECK(BlockIndexCount() == 2);

        // The first block of the network is known from the start.
        BB_CHECK(Submit(BuildGenesisBlock(Params()), &reason) == BLOCK_RESULT_DUPLICATE);

        // A null result pointer is tolerated.
        BB_CHECK(!ProcessBlock(block, NULL, NULL));
    }
}

BB_TEST(chain_accept_orphans_wait_for_parent) {
    CAcceptFixture fx("chain_accept_orphan");
    BB_CHECK(fx.Ready());
    if (fx.Ready()) {
        std::string reason;
        const CBlockIndex* genesis = ChainTip();
        uint32 time = ChainTestNextTime(genesis);
        int64 subsidy = GetBlockSubsidy(1, Params());

        // Three blocks in a row, delivered children first.
        CBlock b1 = ChainTestBlockAt(genesis->m_hash, 1, time, 0, subsidy, fx.m_payTo, fx.m_noTxs);
        CBlock b2 = ChainTestBlockAt(b1.GetHash(), 2, time + 1, 0, subsidy, fx.m_payTo, fx.m_noTxs);
        CBlock b3 = ChainTestBlockAt(b2.GetHash(), 3, time + 2, 0, subsidy, fx.m_payTo, fx.m_noTxs);

        BB_CHECK(Submit(b3, &reason) == BLOCK_RESULT_ORPHAN);
        BB_CHECK(OrphanBlockCount() == 1);
        BB_CHECK(IsOrphanBlock(b3.GetHash()));
        BB_CHECK(!IsOrphanBlock(b2.GetHash()));
        BB_CHECK(GetOrphanRoot(b3.GetHash()) == b3.GetHash());
        BB_CHECK(ChainHeight() == 0);
        BB_CHECK(LookupBlockIndex(b3.GetHash()) == NULL);

        BB_CHECK(Submit(b2, &reason) == BLOCK_RESULT_ORPHAN);
        BB_CHECK(OrphanBlockCount() == 2);
        // The root is the orphan whose parent is missing.
        BB_CHECK(GetOrphanRoot(b3.GetHash()) == b2.GetHash());
        BB_CHECK(GetOrphanRoot(b2.GetHash()) == b2.GetHash());

        // An orphan delivered twice is a duplicate.
        BB_CHECK(Submit(b3, &reason) == BLOCK_RESULT_DUPLICATE);
        BB_CHECK(OrphanBlockCount() == 2);

        // A hash that is not in the pool is its own root.
        BB_CHECK(GetOrphanRoot(b1.GetHash()) == b1.GetHash());

        // The parent arrives and pulls both orphans in.
        BB_CHECK(Submit(b1, &reason) == BLOCK_RESULT_ACCEPTED);
        BB_CHECK(OrphanBlockCount() == 0);
        BB_CHECK(ChainHeight() == 3);
        if (ChainHeight() == 3) {
            BB_CHECK(ChainTip()->m_hash == b3.GetHash());
            BB_CHECK(ChainAt(2)->m_hash == b2.GetHash());
            BB_CHECK(ChainAt(1)->m_hash == b1.GetHash());
        }
    }
}

BB_TEST(chain_accept_orphan_pool_is_bounded) {
    CAcceptFixture fx("chain_accept_orphan_limit");
    BB_CHECK(fx.Ready());
    if (fx.Ready()) {
        std::string reason;
        uint32 time = ChainTestNextTime(ChainTip());
        int64 subsidy = GetBlockSubsidy(2, Params());
        unsigned int total = MAX_ORPHAN_BLOCKS + ORPHAN_OVERFLOW;
        unsigned int orphaned = 0;
        for (unsigned int i = 0; i < total; ++i) {
            CBlock block = ChainTestBlockAt(uint256(UNKNOWN_PARENT_BASE + i), 2, time, i,
                                            subsidy, fx.m_payTo, fx.m_noTxs);
            if (Submit(block, &reason) == BLOCK_RESULT_ORPHAN) {
                ++orphaned;
            }
        }
        BB_CHECK(orphaned == total);
        BB_CHECK(OrphanBlockCount() == MAX_ORPHAN_BLOCKS);
        BB_CHECK(ChainHeight() == 0);

        ClearOrphanBlocks();
        BB_CHECK(OrphanBlockCount() == 0);
    }
}

BB_TEST(chain_accept_rejects_bad_proof_of_work) {
    CAcceptFixture fx("chain_accept_bad_pow");
    BB_CHECK(fx.Ready());
    if (fx.Ready()) {
        std::string reason;
        CBlock block = ChainTestBlockOn(ChainTip(), 0, fx.m_payTo, fx.m_noTxs, 0);
        BB_CHECK(ChainTestFindNonce(block, false));
        BB_CHECK(Submit(block, &reason) == BLOCK_RESULT_INVALID);
        BB_CHECK(!reason.empty());
        BB_CHECK(ChainHeight() == 0);
        BB_CHECK(LookupBlockIndex(block.GetHash()) == NULL);

        // The same block with a working nonce is fine.
        BB_CHECK(ChainTestFindNonce(block, true));
        BB_CHECK(Submit(block, &reason) == BLOCK_RESULT_ACCEPTED);
        BB_CHECK(ChainHeight() == 1);
    }
}

BB_TEST(chain_accept_rejects_wrong_bits) {
    CAcceptFixture fx("chain_accept_bad_bits");
    BB_CHECK(fx.Ready());
    if (fx.Ready()) {
        std::string reason;
        CBlock block = ChainTestBlockOn(ChainTip(), 0, fx.m_payTo, fx.m_noTxs, 0);
        // More work than asked for is still not what the rules demand.
        block.m_header.m_bits = HARDER_THAN_REQUIRED_BITS;
        BB_CHECK(ChainTestFindNonce(block, true));
        BB_CHECK(Submit(block, &reason) == BLOCK_RESULT_INVALID);
        BB_CHECK(!reason.empty());
        BB_CHECK(ChainHeight() == 0);
        BB_CHECK(LookupBlockIndex(block.GetHash()) == NULL);
    }
}

BB_TEST(chain_accept_rejects_bad_merkle_root) {
    CAcceptFixture fx("chain_accept_bad_merkle");
    BB_CHECK(fx.Ready());
    if (fx.Ready()) {
        std::string reason;
        CBlock block = ChainTestBlockOn(ChainTip(), 0, fx.m_payTo, fx.m_noTxs, 0);
        block.m_header.m_merkleRoot.begin()[0] ^= 0x01;
        BB_CHECK(ChainTestFindNonce(block, true));
        BB_CHECK(Submit(block, &reason) == BLOCK_RESULT_INVALID);
        BB_CHECK(!reason.empty());
        BB_CHECK(ChainHeight() == 0);

        // A transaction swapped after the root was computed has the same
        // effect.
        CBlock swapped = ChainTestBlockOn(ChainTip(), 1, fx.m_payTo, fx.m_noTxs, 0);
        swapped.m_vtx[0] = ChainTestCoinbase(1, 2, GetBlockSubsidy(1, Params()), fx.m_payTo);
        BB_CHECK(Submit(swapped, &reason) == BLOCK_RESULT_INVALID);
        BB_CHECK(ChainHeight() == 0);
    }
}

BB_TEST(chain_accept_rejects_old_timestamp) {
    CAcceptFixture fx("chain_accept_old_time");
    BB_CHECK(fx.Ready());
    if (fx.Ready()) {
        std::string reason;
        const CBlockIndex* genesis = ChainTip();
        int64 subsidy = GetBlockSubsidy(1, Params());
        uint32 median = (uint32)genesis->GetMedianTimePast();
        BB_CHECK(median == Params().m_genesisTime);

        // Equal to the median time past is too old.
        CBlock old = ChainTestBlockAt(genesis->m_hash, 1, median, 0, subsidy,
                                      fx.m_payTo, fx.m_noTxs);
        BB_CHECK(Submit(old, &reason) == BLOCK_RESULT_INVALID);
        BB_CHECK(!reason.empty());
        BB_CHECK(ChainHeight() == 0);

        // One second later is acceptable.
        CBlock fresh = ChainTestBlockAt(genesis->m_hash, 1, median + 1, 0, subsidy,
                                        fx.m_payTo, fx.m_noTxs);
        BB_CHECK(Submit(fresh, &reason) == BLOCK_RESULT_ACCEPTED);
        BB_CHECK(ChainHeight() == 1);
    }
}

BB_TEST(chain_accept_rejects_far_future_timestamp) {
    CAcceptFixture fx("chain_accept_future_time");
    BB_CHECK(fx.Ready());
    if (fx.Ready()) {
        std::string reason;
        const CBlockIndex* genesis = ChainTip();
        int64 subsidy = GetBlockSubsidy(1, Params());
        uint32 limit = (uint32)((int64)GetAdjustedTime() + MAX_FUTURE_BLOCK_TIME);

        CBlock tooFar = ChainTestBlockAt(genesis->m_hash, 1, limit + FUTURE_MARGIN, 0, subsidy,
                                         fx.m_payTo, fx.m_noTxs);
        BB_CHECK(Submit(tooFar, &reason) == BLOCK_RESULT_INVALID);
        BB_CHECK(ChainHeight() == 0);

        CBlock atLimit = ChainTestBlockAt(genesis->m_hash, 1, limit, 0, subsidy,
                                          fx.m_payTo, fx.m_noTxs);
        BB_CHECK(Submit(atLimit, &reason) == BLOCK_RESULT_ACCEPTED);
        BB_CHECK(ChainHeight() == 1);
    }
}

BB_TEST(chain_accept_rejects_coinbase_overpay) {
    CAcceptFixture fx("chain_accept_overpay");
    BB_CHECK(fx.Ready());
    if (fx.Ready()) {
        std::string reason;
        const CBlockIndex* genesis = ChainTip();
        uint32 time = ChainTestNextTime(genesis);
        int64 subsidy = GetBlockSubsidy(1, Params());

        CBlock greedy = ChainTestBlockAt(genesis->m_hash, 1, time, 0, subsidy + 1,
                                         fx.m_payTo, fx.m_noTxs);
        BB_CHECK(Submit(greedy, &reason) == BLOCK_RESULT_INVALID);
        BB_CHECK(!reason.empty());
        BB_CHECK(ChainTip() == genesis);
        BB_CHECK(ChainHeight() == 0);

        // The coinbase of the rejected block left no trace in the index.
        CTransaction found;
        int height = 0;
        BB_CHECK(!FindTransaction(greedy.m_vtx[0].GetHash(), found, &height));

        // Offering it again gives the same answer.
        BB_CHECK(Submit(greedy, &reason) == BLOCK_RESULT_INVALID);

        // A block on top of the rejected one is rejected as well.
        CBlock child = ChainTestBlockAt(greedy.GetHash(), 2, time + 1, 0,
                                        GetBlockSubsidy(2, Params()), fx.m_payTo, fx.m_noTxs);
        BB_CHECK(Submit(child, &reason) == BLOCK_RESULT_INVALID);
        BB_CHECK(ChainHeight() == 0);

        // Claiming exactly the subsidy, or less, is allowed.
        CBlock exact = ChainTestBlockAt(genesis->m_hash, 1, time, 1, subsidy,
                                        fx.m_payTo, fx.m_noTxs);
        BB_CHECK(Submit(exact, &reason) == BLOCK_RESULT_ACCEPTED);
        BB_CHECK(ChainHeight() == 1);
        CBlock modest = ChainTestBlockOn(ChainTip(), 0, fx.m_payTo, fx.m_noTxs, -1);
        BB_CHECK(Submit(modest, &reason) == BLOCK_RESULT_ACCEPTED);
        BB_CHECK(ChainHeight() == 2);
    }
}

BB_TEST(chain_accept_rejects_wrong_coinbase_height) {
    CAcceptFixture fx("chain_accept_cb_height");
    BB_CHECK(fx.Ready());
    if (fx.Ready()) {
        std::string reason;
        const CBlockIndex* genesis = ChainTip();
        uint32 time = ChainTestNextTime(genesis);
        int64 subsidy = GetBlockSubsidy(1, Params());

        // The coinbase commits to height 2 in a block at height 1.
        CBlock block = ChainTestBlockAt(genesis->m_hash, 2, time, 0, subsidy,
                                        fx.m_payTo, fx.m_noTxs);
        BB_CHECK(Submit(block, &reason) == BLOCK_RESULT_INVALID);
        BB_CHECK(!reason.empty());
        BB_CHECK(ChainHeight() == 0);
        BB_CHECK(LookupBlockIndex(block.GetHash()) == NULL);
    }
}

BB_TEST(chain_accept_rejects_block_without_parent_hash) {
    CAcceptFixture fx("chain_accept_no_parent");
    BB_CHECK(fx.Ready());
    if (fx.Ready()) {
        std::string reason;
        uint32 time = ChainTestNextTime(ChainTip());
        CBlock block = ChainTestBlockAt(uint256(), 1, time, 0, GetBlockSubsidy(1, Params()),
                                        fx.m_payTo, fx.m_noTxs);
        BB_CHECK(Submit(block, &reason) == BLOCK_RESULT_INVALID);
        BB_CHECK(OrphanBlockCount() == 0);
        BB_CHECK(ChainHeight() == 0);
    }
}

BB_TEST(chain_contextual_coinbase_height_prefix) {
    CKey key;
    BB_CHECK(key.MakeNewKey());
    CScript payTo = ChainTestKeyScript(key);

    // Small heights are single opcodes, larger ones data pushes.
    CTransaction low = ChainTestCoinbase(5, 0, COIN, payTo);
    BB_CHECK(CheckCoinbaseHeight(low, 5));
    BB_CHECK(!CheckCoinbaseHeight(low, 6));
    BB_CHECK(!CheckCoinbaseHeight(low, 4));

    CTransaction high = ChainTestCoinbase(70000, 3, COIN, payTo);
    BB_CHECK(CheckCoinbaseHeight(high, 70000));
    BB_CHECK(!CheckCoinbaseHeight(high, 70001));
    BB_CHECK(!CheckCoinbaseHeight(high, 5));

    // Without an input there is nothing that could commit to a height.
    CTransaction empty;
    BB_CHECK(!CheckCoinbaseHeight(empty, 0));

    // A script shorter than the expected prefix does not match.
    CTransaction truncated = high;
    truncated.m_vin[0].m_scriptSig = CScript();
    BB_CHECK(!CheckCoinbaseHeight(truncated, 70000));
}
// guard hd key derivation for older peers
// rework Berkeley DB cursor scope under load
// clean up RPC error codes on 32-bit builds
