#include "harness.h"

#include <vector>

#include "core_limits.h"
#include "core_types.h"
#include "core_uint256.h"
#include "script_script.h"
#include "tx_fee.h"
#include "tx_inout.h"
#include "tx_outpoint.h"
#include "tx_transaction.h"
#include "miner_template.h"

namespace {

const unsigned int ROOMY_SIZE = 100000;
const unsigned int ROOMY_SIGOPS = 1000;

// A transaction with one input spending output 0 of the given parent and
// one output; the value keeps the hashes of the samples apart.
CTransaction SpendOf(const uint256& parent, int64 value)
{
    ByteVec tag;
    tag.push_back(0x07);
    CScript unlock;
    unlock.PushData(tag);
    CScript lock;
    lock.PushData(tag);

    CTransaction tx;
    tx.m_version = TX_CURRENT_VERSION;
    tx.m_vin.clear();
    tx.m_vout.clear();
    tx.m_lockTime = 0;
    tx.m_vin.push_back(CTxIn(COutPoint(parent, 0), unlock, SEQUENCE_FINAL));
    tx.m_vout.push_back(CTxOut(value, lock));
    return tx;
}

CTxFeeEntry EntryOf(const CTransaction& tx, int64 fee)
{
    return CTxFeeEntry(tx.GetHash(), fee, tx.GetSerializeSize());
}

}

BB_TEST(miner_select_empty_pool)
{
    std::vector<CTransaction> pool;
    std::vector<CTxFeeEntry> entries;
    std::vector<CTransaction> selected;
    int64 fees = -1;
    SelectTemplateTransactions(pool, entries, ROOMY_SIZE, ROOMY_SIGOPS, selected, &fees);
    BB_CHECK(selected.empty());
    BB_CHECK(fees == 0);
}

BB_TEST(miner_select_parent_before_child)
{
    CTransaction parent = SpendOf(uint256(100), 5000);
    CTransaction child = SpendOf(parent.GetHash(), 4000);
    CTransaction grandchild = SpendOf(child.GetHash(), 3000);

    std::vector<CTransaction> pool;
    pool.push_back(grandchild);
    pool.push_back(child);
    pool.push_back(parent);

    // The descendants come first in the candidate order, as they would
    // when they pay more per byte.
    std::vector<CTxFeeEntry> entries;
    entries.push_back(EntryOf(grandchild, 900));
    entries.push_back(EntryOf(child, 500));
    entries.push_back(EntryOf(parent, 100));

    std::vector<CTransaction> selected;
    int64 fees = 0;
    SelectTemplateTransactions(pool, entries, ROOMY_SIZE, ROOMY_SIGOPS, selected, &fees);
    BB_CHECK(selected.size() == 3);
    BB_CHECK(fees == 1500);
    if (selected.size() == 3) {
        BB_CHECK(selected[0] == parent);
        BB_CHECK(selected[1] == child);
        BB_CHECK(selected[2] == grandchild);
    }
}

BB_TEST(miner_select_independent_keep_given_order)
{
    CTransaction a = SpendOf(uint256(1), 1000);
    CTransaction b = SpendOf(uint256(2), 2000);
    CTransaction c = SpendOf(uint256(3), 3000);
    std::vector<CTransaction> pool;
    pool.push_back(a);
    pool.push_back(b);
    pool.push_back(c);

    std::vector<CTxFeeEntry> entries;
    entries.push_back(EntryOf(c, 30));
    entries.push_back(EntryOf(a, 20));
    entries.push_back(EntryOf(b, 10));

    std::vector<CTransaction> selected;
    int64 fees = 0;
    SelectTemplateTransactions(pool, entries, ROOMY_SIZE, ROOMY_SIGOPS, selected, &fees);
    BB_CHECK(selected.size() == 3);
    BB_CHECK(fees == 60);
    if (selected.size() == 3) {
        BB_CHECK(selected[0] == c);
        BB_CHECK(selected[1] == a);
        BB_CHECK(selected[2] == b);
    }
}

BB_TEST(miner_select_size_budget_boundary)
{
    CTransaction a = SpendOf(uint256(1), 1000);
    CTransaction b = SpendOf(uint256(2), 2000);
    std::vector<CTransaction> pool;
    pool.push_back(a);
    pool.push_back(b);
    std::vector<CTxFeeEntry> entries;
    entries.push_back(EntryOf(a, 50));
    entries.push_back(EntryOf(b, 40));
    unsigned int sizeA = a.GetSerializeSize();
    unsigned int sizeB = b.GetSerializeSize();

    std::vector<CTransaction> selected;
    int64 fees = 0;

    // Exactly enough room for both.
    SelectTemplateTransactions(pool, entries, sizeA + sizeB, ROOMY_SIGOPS, selected, &fees);
    BB_CHECK(selected.size() == 2);
    BB_CHECK(fees == 90);

    // One byte short: only the first fits.
    SelectTemplateTransactions(pool, entries, sizeA + sizeB - 1, ROOMY_SIGOPS, selected, &fees);
    BB_CHECK(selected.size() == 1);
    BB_CHECK(fees == 50);
    if (selected.size() == 1) {
        BB_CHECK(selected[0] == a);
    }

    // One byte short of the first: the second still fits.
    SelectTemplateTransactions(pool, entries, sizeA - 1, ROOMY_SIGOPS, selected, &fees);
    BB_CHECK(selected.empty() == (sizeB > sizeA - 1));

    // No room at all.
    SelectTemplateTransactions(pool, entries, 0, ROOMY_SIGOPS, selected, &fees);
    BB_CHECK(selected.empty());
    BB_CHECK(fees == 0);
}

BB_TEST(miner_select_dropped_parent_blocks_child)
{
    CTransaction parent = SpendOf(uint256(100), 5000);
    CTransaction child = SpendOf(parent.GetHash(), 4000);
    CTransaction other = SpendOf(uint256(200), 100);
    std::vector<CTransaction> pool;
    pool.push_back(parent);
    pool.push_back(child);
    pool.push_back(other);

    // The parent has no entry (as when it is not final yet), so neither it
    // nor its child may be placed.
    std::vector<CTxFeeEntry> entries;
    entries.push_back(EntryOf(child, 800));
    entries.push_back(EntryOf(other, 10));

    std::vector<CTransaction> selected;
    int64 fees = 0;
    SelectTemplateTransactions(pool, entries, ROOMY_SIZE, ROOMY_SIGOPS, selected, &fees);
    BB_CHECK(selected.size() == 1);
    BB_CHECK(fees == 10);
    if (selected.size() == 1) {
        BB_CHECK(selected[0] == other);
    }
}

BB_TEST(miner_select_ignores_unknown_and_repeated_entries)
{
    CTransaction a = SpendOf(uint256(1), 1000);
    std::vector<CTransaction> pool;
    pool.push_back(a);

    std::vector<CTxFeeEntry> entries;
    entries.push_back(CTxFeeEntry(uint256(77), 999, 100));
    entries.push_back(EntryOf(a, 25));
    entries.push_back(EntryOf(a, 25));

    std::vector<CTransaction> selected;
    int64 fees = 0;
    SelectTemplateTransactions(pool, entries, ROOMY_SIZE, ROOMY_SIGOPS, selected, &fees);
    BB_CHECK(selected.size() == 1);
    BB_CHECK(fees == 25);
}

BB_TEST(miner_select_null_fee_pointer)
{
    CTransaction a = SpendOf(uint256(1), 1000);
    std::vector<CTransaction> pool;
    pool.push_back(a);
    std::vector<CTxFeeEntry> entries;
    entries.push_back(EntryOf(a, 25));
    std::vector<CTransaction> selected;
    SelectTemplateTransactions(pool, entries, ROOMY_SIZE, ROOMY_SIGOPS, selected, NULL);
    BB_CHECK(selected.size() == 1);
}
