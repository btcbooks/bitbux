#include "harness.h"

#include <string>
#include <vector>

#include "core_amount.h"
#include "core_chain_params.h"
#include "util_log.h"
#include "crypto_key.h"
#include "chain_accept.h"
#include "chain_listener.h"
#include "chain_mempool.h"
#include "chain_reorg.h"
#include "chain_state.h"
#include "chain_test_util.h"

namespace {

// Second coinbase number used for blocks of the competing branch, so that
// they differ from the blocks of the first branch at the same height.
const unsigned int SIDE_BRANCH_NONCE = 7;

int SubmitBlock(const CBlock& block, std::string* reason) {
    int result = BLOCK_RESULT_ERROR;
    ProcessBlock(block, &result, reason);
    return result;
}

} // namespace

BB_TEST(chain_reorg_equal_work_keeps_first_seen) {
    std::string dir = ChainTestOpenLedger("chain_reorg_equal");
    BB_CHECK(ChainInitialized());
    CKey key;
    BB_CHECK(key.MakeNewKey());
    if (ChainInitialized() && key.IsValid()) {
        CScript payTo = ChainTestKeyScript(key);
        std::vector<CTransaction> noTxs;
        std::string reason;
        CBlockIndex* genesis = ChainTip();

        CBlock a1 = ChainTestBlockOn(genesis, 0, payTo, noTxs, 0);
        CBlock b1 = ChainTestBlockOn(genesis, SIDE_BRANCH_NONCE, payTo, noTxs, 0);
        BB_CHECK(a1.GetHash() != b1.GetHash());

        CChainTestRecorder recorder;
        RegisterChainListener(&recorder);

        BB_CHECK(SubmitBlock(a1, &reason) == BLOCK_RESULT_ACCEPTED);
        BB_CHECK_EQUAL_STR(recorder.Joined(), "C1 T1");

        // The competitor is stored but does not take over.
        BB_CHECK(SubmitBlock(b1, &reason) == BLOCK_RESULT_ACCEPTED);
        BB_CHECK_EQUAL_STR(recorder.Joined(), "C1 T1");
        BB_CHECK(ChainHeight() == 1);
        BB_CHECK(ChainTip()->m_hash == a1.GetHash());

        CBlockIndex* side = LookupBlockIndex(b1.GetHash());
        BB_CHECK(side != NULL);
        if (side != NULL) {
            BB_CHECK(!IsInBestChain(side));
            BB_CHECK(side->m_height == 1);
            BB_CHECK(side->m_prev == genesis);
            BB_CHECK(side->m_next == NULL);
            BB_CHECK(side->m_chainWork == ChainTip()->m_chainWork);
            CBlock stored;
            BB_CHECK(ReadBlock(side, stored));
            BB_CHECK(stored.GetHash() == b1.GetHash());
        }
        BB_CHECK(genesis->m_next == ChainTip());

        // Only the coinbase of the best chain is indexed.
        CTransaction found;
        int height = -1;
        BB_CHECK(FindTransaction(a1.m_vtx[0].GetHash(), found, &height));
        BB_CHECK(height == 1);
        BB_CHECK(!FindTransaction(b1.m_vtx[0].GetHash(), found, &height));

        UnregisterChainListener(&recorder);
    }
    ChainTestCloseLedger(dir);
}

BB_TEST(chain_reorg_switches_to_longer_branch) {
    std::string dir = ChainTestOpenLedger("chain_reorg_longer");
    BB_CHECK(ChainInitialized());
    CKey key;
    BB_CHECK(key.MakeNewKey());
    if (ChainInitialized() && key.IsValid()) {
        CScript payTo = ChainTestKeyScript(key);
        std::vector<CTransaction> noTxs;
        std::string reason;
        CBlockIndex* genesis = ChainTip();

        // First branch: two blocks.
        CBlock a1 = ChainTestBlockOn(genesis, 0, payTo, noTxs, 0);
        BB_CHECK(SubmitBlock(a1, &reason) == BLOCK_RESULT_ACCEPTED);
        CBlock a2 = ChainTestBlockOn(ChainTip(), 0, payTo, noTxs, 0);
        BB_CHECK(SubmitBlock(a2, &reason) == BLOCK_RESULT_ACCEPTED);
        BB_CHECK(ChainHeight() == 2);
        CBlockIndex* a1Index = LookupBlockIndex(a1.GetHash());
        CBlockIndex* a2Index = LookupBlockIndex(a2.GetHash());
        BB_CHECK(a1Index != NULL && a2Index != NULL);

        CChainTestRecorder recorder;
        RegisterChainListener(&recorder);

        // Second branch: three blocks from the same root.
        CBlock b1 = ChainTestBlockOn(genesis, SIDE_BRANCH_NONCE, payTo, noTxs, 0);
        BB_CHECK(SubmitBlock(b1, &reason) == BLOCK_RESULT_ACCEPTED);
        CBlockIndex* b1Index = LookupBlockIndex(b1.GetHash());
        BB_CHECK(b1Index != NULL);
        if (a1Index != NULL && a2Index != NULL && b1Index != NULL) {
            CBlock b2 = ChainTestBlockOn(b1Index, SIDE_BRANCH_NONCE, payTo, noTxs, 0);
            BB_CHECK(SubmitBlock(b2, &reason) == BLOCK_RESULT_ACCEPTED);
            CBlockIndex* b2Index = LookupBlockIndex(b2.GetHash());
            BB_CHECK(b2Index != NULL);

            // Equal work so far: nothing has moved and nobody was told.
            BB_CHECK(ChainTip() == a2Index);
            BB_CHECK(recorder.m_events.empty());

            if (b2Index != NULL) {
                CBlock b3 = ChainTestBlockOn(b2Index, SIDE_BRANCH_NONCE, payTo, noTxs, 0);
                BB_CHECK(SubmitBlock(b3, &reason) == BLOCK_RESULT_ACCEPTED);

                // Old blocks leave tip first, new ones arrive lowest first,
                // then one notice about the tip.
                BB_CHECK_EQUAL_STR(recorder.Joined(), "D2 D1 C1 C2 C3 T3");

                BB_CHECK(ChainHeight() == 3);
                BB_CHECK(ChainTip()->m_hash == b3.GetHash());
                BB_CHECK(ChainAt(1) == b1Index);
                BB_CHECK(ChainAt(2) == b2Index);
                BB_CHECK(IsInBestChain(b1Index));
                BB_CHECK(!IsInBestChain(a1Index));
                BB_CHECK(!IsInBestChain(a2Index));
                BB_CHECK(genesis->m_next == b1Index);
                BB_CHECK(b1Index->m_next == b2Index);
                BB_CHECK(a1Index->m_next == NULL);
                BB_CHECK(a2Index->m_next == NULL);

                // The index follows the chain.
                CTransaction found;
                int height = -1;
                BB_CHECK(!FindTransaction(a1.m_vtx[0].GetHash(), found, &height));
                BB_CHECK(!FindTransaction(a2.m_vtx[0].GetHash(), found, &height));
                BB_CHECK(FindTransaction(b1.m_vtx[0].GetHash(), found, &height));
                BB_CHECK(height == 1);
                BB_CHECK(FindTransaction(b3.m_vtx[0].GetHash(), found, &height));
                BB_CHECK(height == 3);

                // The abandoned branch can win again by growing.
                recorder.m_events.clear();
                CBlock a3 = ChainTestBlockOn(a2Index, 0, payTo, noTxs, 0);
                BB_CHECK(SubmitBlock(a3, &reason) == BLOCK_RESULT_ACCEPTED);
                BB_CHECK(ChainTip()->m_hash == b3.GetHash());
                BB_CHECK(recorder.m_events.empty());
                CBlockIndex* a3Index = LookupBlockIndex(a3.GetHash());
                BB_CHECK(a3Index != NULL);
                if (a3Index != NULL) {
                    CBlock a4 = ChainTestBlockOn(a3Index, 0, payTo, noTxs, 0);
                    BB_CHECK(SubmitBlock(a4, &reason) == BLOCK_RESULT_ACCEPTED);
                    BB_CHECK_EQUAL_STR(recorder.Joined(), "D3 D2 D1 C1 C2 C3 C4 T4");
                    BB_CHECK(ChainHeight() == 4);
                    BB_CHECK(ChainTip()->m_hash == a4.GetHash());
                    BB_CHECK(ChainAt(1) == a1Index);
                    BB_CHECK(FindTransaction(a1.m_vtx[0].GetHash(), found, &height));
                    BB_CHECK(height == 1);
                    BB_CHECK(!FindTransaction(b1.m_vtx[0].GetHash(), found, &height));
                }
            }
        }
        UnregisterChainListener(&recorder);
    }
    ChainTestCloseLedger(dir);
}

BB_TEST(chain_reorg_invalid_branch_leaves_chain_untouched) {
    std::string dir = ChainTestOpenLedger("chain_reorg_invalid");
    BB_CHECK(ChainInitialized());
    CKey key;
    BB_CHECK(key.MakeNewKey());
    if (ChainInitialized() && key.IsValid()) {
        CScript payTo = ChainTestKeyScript(key);
        std::vector<CTransaction> noTxs;
        std::string reason;
        CBlockIndex* genesis = ChainTip();

        CBlock a1 = ChainTestBlockOn(genesis, 0, payTo, noTxs, 0);
        BB_CHECK(SubmitBlock(a1, &reason) == BLOCK_RESULT_ACCEPTED);
        CBlockIndex* a1Index = ChainTip();

        CBlock b1 = ChainTestBlockOn(genesis, SIDE_BRANCH_NONCE, payTo, noTxs, 0);
        BB_CHECK(SubmitBlock(b1, &reason) == BLOCK_RESULT_ACCEPTED);
        CBlockIndex* b1Index = LookupBlockIndex(b1.GetHash());
        BB_CHECK(b1Index != NULL);

        if (b1Index != NULL) {
            CChainTestRecorder recorder;
            RegisterChainListener(&recorder);

            // The second block of the competing branch claims too much. The
            // switch is attempted and has to be rolled back completely.
            CBlock bad = ChainTestBlockOn(b1Index, SIDE_BRANCH_NONCE, payTo, noTxs, 1);
            BB_CHECK(SubmitBlock(bad, &reason) == BLOCK_RESULT_INVALID);
            BB_CHECK(!reason.empty());
            BB_CHECK(recorder.m_events.empty());
            BB_CHECK(ChainTip() == a1Index);
            BB_CHECK(ChainHeight() == 1);
            BB_CHECK(genesis->m_next == a1Index);
            BB_CHECK(b1Index->m_next == NULL);
            BB_CHECK(IsBlockMarkedInvalid(bad.GetHash()));
            BB_CHECK(!IsBlockMarkedInvalid(b1.GetHash()));
            CBlockIndex* badIndex = LookupBlockIndex(bad.GetHash());
            BB_CHECK(badIndex != NULL);
            BB_CHECK(HasInvalidAncestor(badIndex));
            BB_CHECK(!HasInvalidAncestor(b1Index));
            BB_CHECK(!HasInvalidAncestor(a1Index));

            CTransaction found;
            int height = -1;
            BB_CHECK(FindTransaction(a1.m_vtx[0].GetHash(), found, &height));
            BB_CHECK(height == 1);
            BB_CHECK(!FindTransaction(b1.m_vtx[0].GetHash(), found, &height));
            BB_CHECK(!FindTransaction(bad.m_vtx[0].GetHash(), found, &height));

            // The valid part of that branch can still win with honest
            // blocks.
            CBlock b2 = ChainTestBlockOn(b1Index, SIDE_BRANCH_NONCE + 1, payTo, noTxs, 0);
            BB_CHECK(SubmitBlock(b2, &reason) == BLOCK_RESULT_ACCEPTED);
            BB_CHECK(ChainTip()->m_hash == b2.GetHash());
            BB_CHECK(ChainHeight() == 2);
            BB_CHECK_EQUAL_STR(recorder.Joined(), "D1 C1 C2 T2");

            UnregisterChainListener(&recorder);
        }
    }
    ChainTestCloseLedger(dir);
}

BB_TEST(chain_reorg_returns_transactions_to_pool) {
    std::string dir = ChainTestOpenLedger("chain_reorg_pool");
    BB_CHECK(ChainInitialized());
    CKey key;
    BB_CHECK(key.MakeNewKey());
    if (ChainInitialized() && key.IsValid()) {
        CScript payTo = ChainTestKeyScript(key);
        std::vector<CTransaction> noTxs;
        std::string reason;
        const int maturity = Params().m_coinbaseMaturity;

        // Enough blocks for the first coinbase to become spendable in the
        // next one.
        std::vector<CBlock> mined;
        BB_CHECK(ChainTestMineBlocks(maturity, payTo, &mined));
        BB_CHECK(ChainHeight() == maturity);
        if (ChainHeight() == maturity && mined.size() == (size_t)maturity) {
            CBlockIndex* base = ChainTip();
            CTransaction spend = ChainTestSpend(key, mined[0].m_vtx[0], 0, payTo, CHAIN_TEST_FEE);
            uint256 spendHash = spend.GetHash();

            // Confirm the spend in a block of the first branch.
            std::vector<CTransaction> txs;
            txs.push_back(spend);
            CBlock a = ChainTestBlockOn(base, 0, payTo, txs, CHAIN_TEST_FEE);
            BB_CHECK(SubmitBlock(a, &reason) == BLOCK_RESULT_ACCEPTED);
            CTransaction found;
            int height = -1;
            BB_CHECK(FindTransaction(spendHash, found, &height));
            BB_CHECK(height == maturity + 1);
            BB_CHECK(MempoolSize() == 0);

            // A longer branch without the spend replaces that block.
            CBlock b1 = ChainTestBlockOn(base, SIDE_BRANCH_NONCE, payTo, noTxs, 0);
            BB_CHECK(SubmitBlock(b1, &reason) == BLOCK_RESULT_ACCEPTED);
            BB_CHECK(MempoolSize() == 0);
            CBlockIndex* b1Index = LookupBlockIndex(b1.GetHash());
            BB_CHECK(b1Index != NULL);
            if (b1Index != NULL) {
                CChainTestRecorder recorder;
                RegisterChainListener(&recorder);
                CBlock b2 = ChainTestBlockOn(b1Index, SIDE_BRANCH_NONCE, payTo, noTxs, 0);
                BB_CHECK(SubmitBlock(b2, &reason) == BLOCK_RESULT_ACCEPTED);
                BB_CHECK(ChainTip()->m_hash == b2.GetHash());

                // The spend is unconfirmed again and waits in the pool.
                BB_CHECK(MempoolContains(spendHash));
                BB_CHECK(MempoolSize() == 1);
                BB_CHECK(FindTransaction(spendHash, found, &height));
                BB_CHECK(height == -1);
                int64 fee = 0;
                BB_CHECK(MempoolGetFee(spendHash, &fee));
                BB_CHECK(fee == CHAIN_TEST_FEE);
                BB_CHECK(!recorder.Joined().empty());

                // Mining it on the new branch empties the pool again.
                CBlock b3 = ChainTestBlockOn(ChainTip(), SIDE_BRANCH_NONCE, payTo, txs,
                                             CHAIN_TEST_FEE);
                BB_CHECK(SubmitBlock(b3, &reason) == BLOCK_RESULT_ACCEPTED);
                BB_CHECK(MempoolSize() == 0);
                BB_CHECK(FindTransaction(spendHash, found, &height));
                BB_CHECK(height == maturity + 3);
                UnregisterChainListener(&recorder);
            }
        }
    }
    ChainTestCloseLedger(dir);
}

BB_TEST(chain_reorg_set_best_chain_argument_checks) {
    std::string dir = ChainTestOpenLedger("chain_reorg_args");
    BB_CHECK(ChainInitialized());
    if (ChainInitialized()) {
        bool invalid = true;
        std::string reason;
        BB_CHECK(!SetBestChain(NULL, &invalid, &reason));
        BB_CHECK(!invalid);
        BB_CHECK(!reason.empty());

        // Asking for the tip that is already set is a no-op.
        BB_CHECK(SetBestChain(ChainTip(), NULL, NULL));
        BB_CHECK(ChainHeight() == 0);

        // Nothing has more work than the tip, so nothing to activate.
        BB_CHECK(ActivateBestChain());
        BB_CHECK(ChainHeight() == 0);
        BB_CHECK(!HasInvalidAncestor(ChainTip()));
        BB_CHECK(!HasInvalidAncestor(NULL));
    }
    ChainTestCloseLedger(dir);
}
// relax addr relay
// inline mempool eviction path
// refactor tx relay filter for older peers
// split logging categories on shutdown
