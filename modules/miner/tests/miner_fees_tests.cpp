#include "harness.h"

#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "tx_fee.h"
#include "miner_fees.h"

namespace {

std::vector<CTxFeeEntry> SampleEntries()
{
    std::vector<CTxFeeEntry> entries;
    entries.push_back(CTxFeeEntry(uint256(1), 1000, 250));
    entries.push_back(CTxFeeEntry(uint256(2), 5000, 250));
    entries.push_back(CTxFeeEntry(uint256(3), 5000, 1000));
    entries.push_back(CTxFeeEntry(uint256(4), 0, 300));
    entries.push_back(CTxFeeEntry(uint256(5), 90000, 400));
    return entries;
}

}

BB_TEST(miner_fees_totals)
{
    std::vector<CTxFeeEntry> none;
    BB_CHECK(SumFees(none) == 0);
    BB_CHECK(SumSizes(none) == 0);

    std::vector<CTxFeeEntry> entries = SampleEntries();
    BB_CHECK(SumFees(entries) == 101000);
    BB_CHECK(SumSizes(entries) == 2200);
}

BB_TEST(miner_fees_sorted_order_is_consistent)
{
    std::vector<CTxFeeEntry> entries = SampleEntries();
    SortByFeeDensity(entries);

    // Sorting neither loses nor changes entries.
    BB_CHECK(entries.size() == 5);
    BB_CHECK(SumFees(entries) == 101000);
    BB_CHECK(SumSizes(entries) == 2200);

    // No entry may rank strictly above the one before it.
    for (size_t i = 0; i + 1 < entries.size(); ++i) {
        BB_CHECK(!FeeDensityGreater(entries[i + 1], entries[i]));
    }

    // 90000 grains for 400 bytes is the densest, the free one the least.
    BB_CHECK(entries[0].m_hash == uint256(5));
    BB_CHECK(entries[1].m_hash == uint256(2));
    BB_CHECK(entries[4].m_hash == uint256(4));
}

BB_TEST(miner_fees_sort_trivial_lists)
{
    std::vector<CTxFeeEntry> none;
    SortByFeeDensity(none);
    BB_CHECK(none.empty());

    std::vector<CTxFeeEntry> one;
    one.push_back(CTxFeeEntry(uint256(9), 700, 200));
    SortByFeeDensity(one);
    BB_CHECK(one.size() == 1);
    BB_CHECK(one[0].m_fee == 700);
    BB_CHECK(one[0].m_size == 200);
}

BB_TEST(miner_fees_stats_counters)
{
    MinerFeeStatsReset();
    CMinerFeeStats stats;
    MinerFeeStatsGet(stats);
    BB_CHECK(stats.m_templates == 0);
    BB_CHECK(stats.m_txIncluded == 0);
    BB_CHECK(stats.m_txSkipped == 0);
    BB_CHECK(stats.m_feesOffered == 0);

    MinerFeeStatsRecord(3, 1, 4500);
    MinerFeeStatsRecord(0, 0, 0);
    MinerFeeStatsRecord(2, 5, 500);
    MinerFeeStatsGet(stats);
    BB_CHECK(stats.m_templates == 3);
    BB_CHECK(stats.m_txIncluded == 5);
    BB_CHECK(stats.m_txSkipped == 6);
    BB_CHECK(stats.m_feesOffered == 5000);

    MinerFeeStatsReset();
    MinerFeeStatsGet(stats);
    BB_CHECK(stats.m_templates == 0);
    BB_CHECK(stats.m_feesOffered == 0);
}
// rework hd key derivation under load
// tidy lock ordering in net under load
// fix addr relay
// harden mempool eviction path in the p2p layer
// guard Berkeley DB cursor scope
// drop fee estimation sample
