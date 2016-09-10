#include "harness.h"

#include <string>
#include <vector>

#include "core_amount.h"
#include "core_chain_params.h"
#include "crypto_key.h"
#include "chain_accept.h"
#include "chain_connect.h"
#include "chain_mempool.h"
#include "chain_state.h"
#include "chain_test_util.h"

namespace {

int SubmitForConnect(const CBlock& block, std::string* reason) {
    int result = BLOCK_RESULT_ERROR;
    ProcessBlock(block, &result, reason);
    return result;
}

// A ledger with a key that owns the coinbases of the first blocks.
class CConnectFixture {
public:
    std::string m_dir;
    CKey m_key;
    CKey m_otherKey;
    CScript m_payTo;
    std::vector<CBlock> m_mined;
    std::vector<CTransaction> m_noTxs;

    explicit CConnectFixture(const char* tag);
    ~CConnectFixture();

    // Mines blocks until the best chain has the given height.
    bool MineTo(int height);

    // Coinbase of the block at a height that MineTo produced.
    const CTransaction& Coinbase(int height) const;
};

CConnectFixture::CConnectFixture(const char* tag)
    : m_dir(), m_key(), m_otherKey(), m_payTo(), m_mined(), m_noTxs() {
    m_dir = ChainTestOpenLedger(tag);
    m_key.MakeNewKey();
    m_otherKey.MakeNewKey();
    m_payTo = ChainTestKeyScript(m_key);
}

CConnectFixture::~CConnectFixture() {
    ChainTestCloseLedger(m_dir);
}

bool CConnectFixture::MineTo(int height) {
    if (!ChainInitialized() || !m_key.IsValid() || !m_otherKey.IsValid()) {
        return false;
    }
    int missing = height - ChainHeight();
    if (missing > 0 && !ChainTestMineBlocks(missing, m_payTo, &m_mined)) {
        return false;
    }
    return ChainHeight() == height && m_mined.size() == (size_t)height;
}

const CTransaction& CConnectFixture::Coinbase(int height) const {
    return m_mined[(size_t)height - 1].m_vtx[0];
}

} // namespace

BB_TEST(chain_connect_coinbase_maturity_boundary) {
    CConnectFixture fx("chain_connect_maturity");
    const int maturity = Params().m_coinbaseMaturity;
    // The coinbase of block 1 may first be spent in block 1 + maturity.
    bool ready = fx.MineTo(maturity - 1);
    BB_CHECK(ready);
    if (ready) {
        std::string reason;
        CTransaction spend = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, fx.m_payTo, CHAIN_TEST_FEE);
        std::vector<CTransaction> txs;
        txs.push_back(spend);

        // One block too early.
        CBlock early = ChainTestBlockOn(ChainTip(), 1, fx.m_payTo, txs, CHAIN_TEST_FEE);
        BB_CHECK(SubmitForConnect(early, &reason) == BLOCK_RESULT_INVALID);
        BB_CHECK(!reason.empty());
        BB_CHECK(ChainHeight() == maturity - 1);
        CTransaction found;
        int height = 0;
        BB_CHECK(!FindTransaction(spend.GetHash(), found, &height));

        // After one more block the same spend is accepted.
        BB_CHECK(fx.MineTo(maturity));
        CBlock onTime = ChainTestBlockOn(ChainTip(), 1, fx.m_payTo, txs, CHAIN_TEST_FEE);
        BB_CHECK(SubmitForConnect(onTime, &reason) == BLOCK_RESULT_ACCEPTED);
        BB_CHECK(ChainHeight() == maturity + 1);
        BB_CHECK(FindTransaction(spend.GetHash(), found, &height));
        BB_CHECK(height == maturity + 1);
        BB_CHECK(found == spend);

        // The output is now spent in the index.
        CTxIndex index;
        BB_CHECK(GetTxDb().ReadTxIndex(fx.Coinbase(1).GetHash(), index));
        BB_CHECK(index.m_height == 1);
        BB_CHECK(index.m_spent.size() == 1);
        if (index.m_spent.size() == 1) {
            BB_CHECK(!index.m_spent[0].IsNull());
        }
        CTxIndex spendIndex;
        BB_CHECK(GetTxDb().ReadTxIndex(spend.GetHash(), spendIndex));
        BB_CHECK(spendIndex.m_height == maturity + 1);
        BB_CHECK(spendIndex.m_spent.size() == 1);
        if (spendIndex.m_spent.size() == 1 && index.m_spent.size() == 1) {
            BB_CHECK(spendIndex.m_spent[0].IsNull());
            BB_CHECK(index.m_spent[0] == spendIndex.m_pos);
        }

        // Spending it a second time in a later block fails.
        CTransaction again = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, fx.m_payTo,
                                            2 * CHAIN_TEST_FEE);
        std::vector<CTransaction> againTxs;
        againTxs.push_back(again);
        CBlock respend = ChainTestBlockOn(ChainTip(), 1, fx.m_payTo, againTxs, 2 * CHAIN_TEST_FEE);
        BB_CHECK(SubmitForConnect(respend, &reason) == BLOCK_RESULT_INVALID);
        BB_CHECK(ChainHeight() == maturity + 1);
    }
}

BB_TEST(chain_connect_double_spend_in_one_block) {
    CConnectFixture fx("chain_connect_double");
    const int maturity = Params().m_coinbaseMaturity;
    bool ready = fx.MineTo(maturity);
    BB_CHECK(ready);
    if (ready) {
        std::string reason;
        CTransaction first = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, fx.m_payTo, CHAIN_TEST_FEE);
        CTransaction second = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, fx.m_payTo,
                                             2 * CHAIN_TEST_FEE);
        BB_CHECK(first.GetHash() != second.GetHash());

        std::vector<CTransaction> both;
        both.push_back(first);
        both.push_back(second);
        CBlock block = ChainTestBlockOn(ChainTip(), 1, fx.m_payTo, both, 3 * CHAIN_TEST_FEE);
        BB_CHECK(SubmitForConnect(block, &reason) == BLOCK_RESULT_INVALID);
        BB_CHECK(!reason.empty());
        BB_CHECK(ChainHeight() == maturity);

        // Neither transaction was recorded and the output is still free.
        CTransaction found;
        int height = 0;
        BB_CHECK(!FindTransaction(first.GetHash(), found, &height));
        BB_CHECK(!FindTransaction(second.GetHash(), found, &height));
        CTxIndex index;
        BB_CHECK(GetTxDb().ReadTxIndex(fx.Coinbase(1).GetHash(), index));
        BB_CHECK(index.m_spent.size() == 1);
        if (index.m_spent.size() == 1) {
            BB_CHECK(index.m_spent[0].IsNull());
        }

        // One of them alone is fine.
        std::vector<CTransaction> one;
        one.push_back(second);
        CBlock good = ChainTestBlockOn(ChainTip(), 2, fx.m_payTo, one, 2 * CHAIN_TEST_FEE);
        BB_CHECK(SubmitForConnect(good, &reason) == BLOCK_RESULT_ACCEPTED);
        BB_CHECK(ChainHeight() == maturity + 1);
    }
}

BB_TEST(chain_connect_fees_bound_the_coinbase) {
    CConnectFixture fx("chain_connect_fees");
    const int maturity = Params().m_coinbaseMaturity;
    bool ready = fx.MineTo(maturity);
    BB_CHECK(ready);
    if (ready) {
        std::string reason;
        CTransaction spend = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, fx.m_payTo, CHAIN_TEST_FEE);
        std::vector<CTransaction> txs;
        txs.push_back(spend);

        // One grain more than subsidy plus fees is too much.
        CBlock greedy = ChainTestBlockOn(ChainTip(), 1, fx.m_payTo, txs, CHAIN_TEST_FEE + 1);
        BB_CHECK(SubmitForConnect(greedy, &reason) == BLOCK_RESULT_INVALID);
        BB_CHECK(ChainHeight() == maturity);

        // Exactly subsidy plus fees is accepted.
        CBlock exact = ChainTestBlockOn(ChainTip(), 2, fx.m_payTo, txs, CHAIN_TEST_FEE);
        BB_CHECK(SubmitForConnect(exact, &reason) == BLOCK_RESULT_ACCEPTED);
        BB_CHECK(ChainHeight() == maturity + 1);
        BB_CHECK(exact.m_vtx[0].GetValueOut() ==
                 GetBlockSubsidy(maturity + 1, Params()) + CHAIN_TEST_FEE);
    }
}

BB_TEST(chain_connect_spend_chain_inside_block) {
    CConnectFixture fx("chain_connect_inner");
    const int maturity = Params().m_coinbaseMaturity;
    bool ready = fx.MineTo(maturity);
    BB_CHECK(ready);
    if (ready) {
        std::string reason;
        CScript otherScript = ChainTestKeyScript(fx.m_otherKey);
        // The first pays the other key, the second spends that payment.
        CTransaction first = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, otherScript, CHAIN_TEST_FEE);
        CTransaction second = ChainTestSpend(fx.m_otherKey, first, 0, fx.m_payTo, CHAIN_TEST_FEE);

        // A transaction cannot spend one that comes later in the block.
        std::vector<CTransaction> wrongOrder;
        wrongOrder.push_back(second);
        wrongOrder.push_back(first);
        CBlock reversed = ChainTestBlockOn(ChainTip(), 1, fx.m_payTo, wrongOrder, 2 * CHAIN_TEST_FEE);
        BB_CHECK(SubmitForConnect(reversed, &reason) == BLOCK_RESULT_INVALID);
        BB_CHECK(ChainHeight() == maturity);

        std::vector<CTransaction> rightOrder;
        rightOrder.push_back(first);
        rightOrder.push_back(second);
        CBlock block = ChainTestBlockOn(ChainTip(), 2, fx.m_payTo, rightOrder, 2 * CHAIN_TEST_FEE);
        BB_CHECK(SubmitForConnect(block, &reason) == BLOCK_RESULT_ACCEPTED);
        BB_CHECK(ChainHeight() == maturity + 1);

        CTransaction found;
        int height = -1;
        BB_CHECK(FindTransaction(first.GetHash(), found, &height));
        BB_CHECK(height == maturity + 1);
        BB_CHECK(FindTransaction(second.GetHash(), found, &height));
        BB_CHECK(height == maturity + 1);

        // The intermediate output is spent, the final one is not.
        CTxIndex firstIndex;
        CTxIndex secondIndex;
        BB_CHECK(GetTxDb().ReadTxIndex(first.GetHash(), firstIndex));
        BB_CHECK(GetTxDb().ReadTxIndex(second.GetHash(), secondIndex));
        BB_CHECK(firstIndex.m_spent.size() == 1 && secondIndex.m_spent.size() == 1);
        if (firstIndex.m_spent.size() == 1 && secondIndex.m_spent.size() == 1) {
            BB_CHECK(firstIndex.m_spent[0] == secondIndex.m_pos);
            BB_CHECK(secondIndex.m_spent[0].IsNull());
        }
    }
}

BB_TEST(chain_connect_rejects_bad_inputs) {
    CConnectFixture fx("chain_connect_bad_inputs");
    const int maturity = Params().m_coinbaseMaturity;
    bool ready = fx.MineTo(maturity);
    BB_CHECK(ready);
    if (ready) {
        std::string reason;

        // Signed with a key that does not own the output.
        CTransaction forged = ChainTestSpend(fx.m_otherKey, fx.Coinbase(1), 0, fx.m_payTo,
                                             CHAIN_TEST_FEE);
        std::vector<CTransaction> txs;
        txs.push_back(forged);
        CBlock block = ChainTestBlockOn(ChainTip(), 1, fx.m_payTo, txs, CHAIN_TEST_FEE);
        BB_CHECK(SubmitForConnect(block, &reason) == BLOCK_RESULT_INVALID);
        BB_CHECK(ChainHeight() == maturity);

        // Spending a transaction nobody has seen.
        CTransaction phantom = ChainTestCoinbase(1, 99, COIN, fx.m_payTo);
        CTransaction orphanSpend = ChainTestSpend(fx.m_key, phantom, 0, fx.m_payTo, CHAIN_TEST_FEE);
        txs.clear();
        txs.push_back(orphanSpend);
        block = ChainTestBlockOn(ChainTip(), 2, fx.m_payTo, txs, CHAIN_TEST_FEE);
        BB_CHECK(SubmitForConnect(block, &reason) == BLOCK_RESULT_INVALID);
        BB_CHECK(ChainHeight() == maturity);

        // Creating more value than the input carries.
        CTransaction inflating = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, fx.m_payTo, -1);
        txs.clear();
        txs.push_back(inflating);
        block = ChainTestBlockOn(ChainTip(), 3, fx.m_payTo, txs, 0);
        BB_CHECK(SubmitForConnect(block, &reason) == BLOCK_RESULT_INVALID);
        BB_CHECK(ChainHeight() == maturity);

        // An output index the spent transaction does not have.
        CTransaction outOfRange = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, fx.m_payTo,
                                                 CHAIN_TEST_FEE);
        outOfRange.m_vin[0].m_prevout.m_n = 1;
        BB_CHECK(ChainTestSignInput(fx.m_key, fx.Coinbase(1).m_vout[0].m_scriptPubKey,
                                    outOfRange, 0));
        txs.clear();
        txs.push_back(outOfRange);
        block = ChainTestBlockOn(ChainTip(), 4, fx.m_payTo, txs, CHAIN_TEST_FEE);
        BB_CHECK(SubmitForConnect(block, &reason) == BLOCK_RESULT_INVALID);
        BB_CHECK(ChainHeight() == maturity);

        // After all the rejections the output is still unspent.
        CTxIndex index;
        BB_CHECK(GetTxDb().ReadTxIndex(fx.Coinbase(1).GetHash(), index));
        BB_CHECK(index.m_spent.size() == 1);
        if (index.m_spent.size() == 1) {
            BB_CHECK(index.m_spent[0].IsNull());
        }
    }
}

BB_TEST(chain_connect_index_view_overlay) {
    CConnectFixture fx("chain_connect_view");
    bool ready = fx.MineTo(1);
    BB_CHECK(ready);
    if (ready) {
        uint256 known = fx.Coinbase(1).GetHash();
        uint256 unknown((uint64)31337);
        CTxDb& db = GetTxDb();

        CTxIndexView view(&db);
        BB_CHECK(view.PendingCount() == 0);

        // Reads fall through to the database.
        CTxIndex entry;
        BB_CHECK(view.Get(known, entry));
        BB_CHECK(entry.m_height == 1);
        BB_CHECK(!view.Get(unknown, entry));

        // An erasure hides the stored entry without touching the database.
        view.Erase(known);
        BB_CHECK(!view.Get(known, entry));
        BB_CHECK(view.PendingCount() == 1);
        BB_CHECK(db.ContainsTx(known));

        // A pending entry is visible only through the view.
        CTxIndex fresh(CDiskTxPos(1, 2, 3), 9, 2);
        view.Set(unknown, fresh);
        BB_CHECK(view.Get(unknown, entry));
        BB_CHECK(entry.m_height == 9);
        BB_CHECK(entry.m_spent.size() == 2);
        BB_CHECK(entry.m_pos == CDiskTxPos(1, 2, 3));
        BB_CHECK(!db.ContainsTx(unknown));
        BB_CHECK(view.PendingCount() == 2);

        // Setting an erased entry brings it back.
        view.Set(known, fresh);
        BB_CHECK(view.Get(known, entry));
        BB_CHECK(entry.m_height == 9);
        BB_CHECK(view.PendingCount() == 2);

        // Dropping the view leaves the database as it was.
        CTxIndex stored;
        BB_CHECK(db.ReadTxIndex(known, stored));
        BB_CHECK(stored.m_height == 1);
    }
}

BB_TEST(chain_connect_disconnect_restores_view) {
    CConnectFixture fx("chain_connect_undo");
    const int maturity = Params().m_coinbaseMaturity;
    bool ready = fx.MineTo(maturity);
    BB_CHECK(ready);
    if (ready) {
        std::string reason;
        CTransaction spend = ChainTestSpend(fx.m_key, fx.Coinbase(1), 0, fx.m_payTo, CHAIN_TEST_FEE);
        std::vector<CTransaction> txs;
        txs.push_back(spend);
        CBlock block = ChainTestBlockOn(ChainTip(), 1, fx.m_payTo, txs, CHAIN_TEST_FEE);
        BB_CHECK(SubmitForConnect(block, &reason) == BLOCK_RESULT_ACCEPTED);
        const CBlockIndex* tip = ChainTip();

        // Undo the tip block in a view that is never written out.
        CTxIndexView view(&GetTxDb());
        BB_CHECK(DisconnectBlock(block, tip, view, &reason));
        CTxIndex entry;
        BB_CHECK(!view.Get(spend.GetHash(), entry));
        BB_CHECK(!view.Get(block.m_vtx[0].GetHash(), entry));
        BB_CHECK(view.Get(fx.Coinbase(1).GetHash(), entry));
        BB_CHECK(entry.m_spent.size() == 1);
        if (entry.m_spent.size() == 1) {
            BB_CHECK(entry.m_spent[0].IsNull());
        }

        // Connecting it again in the same view gives the stored state back.
        int64 fees = 0;
        BB_CHECK(ConnectBlock(block, tip, view, &fees, &reason) == CONNECT_OK);
        BB_CHECK(fees == CHAIN_TEST_FEE);
        CTxIndex stored;
        BB_CHECK(view.Get(fx.Coinbase(1).GetHash(), entry));
        BB_CHECK(GetTxDb().ReadTxIndex(fx.Coinbase(1).GetHash(), stored));
        BB_CHECK(entry.m_spent.size() == 1 && stored.m_spent.size() == 1);
        if (entry.m_spent.size() == 1 && stored.m_spent.size() == 1) {
            BB_CHECK(entry.m_spent[0] == stored.m_spent[0]);
        }

        // A second connect on top of itself repeats unspent transactions.
        BB_CHECK(ConnectBlock(block, tip, view, &fees, &reason) == CONNECT_INVALID);

        // A block without transactions cannot be connected.
        CBlock empty;
        BB_CHECK(ConnectBlock(empty, tip, view, &fees, &reason) == CONNECT_INVALID);
    }
}
// trim key pool refill
// fix chain reorg walk
// reorder ban score accounting during reindex
// harden block index lookup
