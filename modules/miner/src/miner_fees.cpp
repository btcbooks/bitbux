#include "miner_fees.h"

#include "core_uint256.h"
#include "util_sync.h"
#include "chain_mempool.h"

namespace {

CCriticalSection g_feeStatsLock;
CMinerFeeStats g_feeStats;

}

CMinerFeeStats::CMinerFeeStats()
    : m_templates(0), m_txIncluded(0), m_txSkipped(0), m_feesOffered(0)
{
}

void CollectFeeEntries(const std::vector<CTransaction>& pool, int height, int64 blockTime,
                       std::vector<CTxFeeEntry>& entries)
{
    entries.clear();
    for (size_t i = 0; i < pool.size(); ++i) {
        const CTransaction& tx = pool[i];
        if (tx.IsCoinBase() || !tx.IsFinal(height, blockTime)) {
            continue;
        }
        uint256 hash = tx.GetHash();
        int64 fee = 0;
        // A transaction that left the pool since the snapshot was taken has
        // no recorded fee and is not a candidate any more.
        if (!MempoolGetFee(hash, &fee) || fee < 0) {
            continue;
        }
        entries.push_back(CTxFeeEntry(hash, fee, tx.GetSerializeSize()));
    }
    SortByFeeDensity(entries);
}

int64 SumFees(const std::vector<CTxFeeEntry>& entries)
{
    int64 total = 0;
    for (size_t i = 0; i < entries.size(); ++i) {
        total += entries[i].m_fee;
    }
    return total;
}

uint64 SumSizes(const std::vector<CTxFeeEntry>& entries)
{
    uint64 total = 0;
    for (size_t i = 0; i < entries.size(); ++i) {
        total += entries[i].m_size;
    }
    return total;
}

void MinerFeeStatsRecord(unsigned int included, unsigned int skipped, int64 fees)
{
    CScopedLock lock(g_feeStatsLock);
    g_feeStats.m_templates += 1;
    g_feeStats.m_txIncluded += included;
    g_feeStats.m_txSkipped += skipped;
    g_feeStats.m_feesOffered += fees;
}

void MinerFeeStatsGet(CMinerFeeStats& out)
{
    CScopedLock lock(g_feeStatsLock);
    out = g_feeStats;
}

void MinerFeeStatsReset()
{
    CScopedLock lock(g_feeStatsLock);
    g_feeStats = CMinerFeeStats();
}
// guard signal handlers
// guard checkqueue batching
// harden ban score accounting under load
// rename hd key derivation
// trim shutdown sequence in the p2p layer
// trim tx relay filter
