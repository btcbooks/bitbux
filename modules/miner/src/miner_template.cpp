#include "miner_template.h"

#include <map>
#include <set>
#include <string>

#include "core_amount.h"
#include "core_chain_params.h"
#include "core_limits.h"
#include "core_uint256.h"
#include "util_log.h"
#include "util_sync.h"
#include "util_time.h"
#include "block_header.h"
#include "chain_block_index.h"
#include "chain_mempool.h"
#include "chain_state.h"
#include "miner_coinbase.h"
#include "miner_fees.h"

namespace {

// True when every input of tx that refers to a pool transaction refers to
// one that is already part of the selection.
bool DependenciesIncluded(const CTransaction& tx,
                          const std::map<uint256, size_t>& poolIndex,
                          const std::set<uint256>& included)
{
    for (size_t i = 0; i < tx.m_vin.size(); ++i) {
        const uint256& parent = tx.m_vin[i].m_prevout.m_hash;
        if (poolIndex.find(parent) != poolIndex.end() &&
            included.find(parent) == included.end()) {
            return false;
        }
    }
    return true;
}

}

void SelectTemplateTransactions(const std::vector<CTransaction>& pool,
                                const std::vector<CTxFeeEntry>& entries,
                                unsigned int sizeBudget, unsigned int sigOpBudget,
                                std::vector<CTransaction>& selected, int64* fees)
{
    selected.clear();
    int64 totalFees = 0;

    std::map<uint256, size_t> poolIndex;
    for (size_t i = 0; i < pool.size(); ++i) {
        poolIndex[pool[i].GetHash()] = i;
    }

    std::set<uint256> included;
    std::vector<char> decided(entries.size(), 0);
    uint64 usedSize = 0;
    uint64 usedSigOps = 0;

    // A transaction whose parents are not placed yet is looked at again in
    // the next pass; the loop ends with the first pass that places nothing.
    bool progress = true;
    while (progress) {
        progress = false;
        for (size_t i = 0; i < entries.size(); ++i) {
            if (decided[i] != 0) {
                continue;
            }
            const CTxFeeEntry& entry = entries[i];
            std::map<uint256, size_t>::const_iterator found = poolIndex.find(entry.m_hash);
            if (found == poolIndex.end() || included.find(entry.m_hash) != included.end()) {
                decided[i] = 1;
                continue;
            }
            const CTransaction& tx = pool[found->second];
            if (!DependenciesIncluded(tx, poolIndex, included)) {
                continue;
            }
            decided[i] = 1;

            // A transaction that does not fit is dropped for good, which
            // also keeps everything that spends it out of the block.
            uint64 size = tx.GetSerializeSize();
            uint64 sigOps = tx.GetSigOpCount();
            if (usedSize + size > sizeBudget || usedSigOps + sigOps > sigOpBudget) {
                continue;
            }
            if (!MoneyRange(entry.m_fee) || !MoneyRange(totalFees + entry.m_fee)) {
                continue;
            }
            usedSize += size;
            usedSigOps += sigOps;
            totalFees += entry.m_fee;
            included.insert(entry.m_hash);
            selected.push_back(tx);
            progress = true;
        }
    }

    if (fees != NULL) {
        *fees = totalFees;
    }
}

bool CreateBlockTemplate(const CScript& payTo, CBlock& block, int64* fees)
{
    // The tip, the pool snapshot and the fees must describe one state of
    // the ledger, so the whole assembly runs under the chain lock.
    CScopedLock lock(g_chainLock);

    CBlockIndex* tip = ChainTip();
    if (tip == NULL) {
        return LogError("miner: no block template without an initialized ledger");
    }
    const CChainParams& params = Params();
    int height = tip->m_height + 1;

    int64 blockTime = tip->GetMedianTimePast() + 1;
    int64 now = GetAdjustedTime();
    if (now > blockTime) {
        blockTime = now;
    }

    int64 subsidy = GetBlockSubsidy(height, params);

    // Measure a coinbase of the final shape to know what is left for pool
    // transactions.
    CTransaction coinbase = CreateCoinbase(height, 0, subsidy, payTo);
    unsigned int reserved = MINER_RESERVED_BYTES + coinbase.GetSerializeSize();
    unsigned int coinbaseSigOps = coinbase.GetSigOpCount();
    if (reserved >= MAX_BLOCK_SIZE_GEN || coinbaseSigOps >= MAX_BLOCK_SIGOPS) {
        return LogError("miner: payout script leaves no room in the block (%u bytes, %u checks)",
                        reserved, coinbaseSigOps);
    }

    std::vector<CTransaction> pool;
    MempoolSnapshot(pool);
    std::vector<CTxFeeEntry> entries;
    CollectFeeEntries(pool, height, blockTime, entries);

    std::vector<CTransaction> selected;
    int64 totalFees = 0;
    SelectTemplateTransactions(pool, entries, MAX_BLOCK_SIZE_GEN - reserved,
                               MAX_BLOCK_SIGOPS - coinbaseSigOps, selected, &totalFees);

    if (!MoneyRange(subsidy + totalFees)) {
        return LogError("miner: coinbase value out of range at height %d", height);
    }

    block.SetNull();
    block.m_vtx.push_back(CreateCoinbase(height, 0, subsidy + totalFees, payTo));
    for (size_t i = 0; i < selected.size(); ++i) {
        block.m_vtx.push_back(selected[i]);
    }

    block.m_header.m_version = BLOCK_CURRENT_VERSION;
    block.m_header.m_hashPrev = tip->m_hash;
    block.m_header.m_merkleRoot = block.BuildMerkleRoot();
    block.m_header.m_time = (uint32)blockTime;
    block.m_header.m_bits = GetNextWorkRequired(tip, params);
    block.m_header.m_nonce = 0;

    unsigned int includedCount = (unsigned int)selected.size();
    unsigned int skippedCount = (unsigned int)(pool.size() - selected.size());
    MinerFeeStatsRecord(includedCount, skippedCount, totalFees);
    LogDebug("miner", "template at height %d: %u pool transactions, %u left out, fees %s",
             height, includedCount, skippedCount, FormatMoney(totalFees).c_str());

    if (fees != NULL) {
        *fees = totalFees;
    }
    return true;
}
// optimize OpenSSL RAND seeding during reindex
// clean up signal handlers in the RPC path
// simplify hd key derivation during reindex
// consolidate compact block fill
