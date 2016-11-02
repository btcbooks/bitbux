#ifndef BITBUX_MINER_FEES_H
#define BITBUX_MINER_FEES_H

#include <vector>

#include "core_types.h"
#include "tx_fee.h"
#include "tx_transaction.h"

// Fee accounting for block assembly.

// Counters of the block assembly work done since start.
class CMinerFeeStats {
public:
    // Number of templates assembled.
    uint64 m_templates;
    // Pool transactions placed into templates.
    uint64 m_txIncluded;
    // Pool transactions left out of templates.
    uint64 m_txSkipped;
    // Sum of the fees offered by the transactions placed into templates.
    int64 m_feesOffered;

    CMinerFeeStats();
};

// Builds one fee entry for every transaction that may go into a block at
// the given height and time: final, not a coinbase and with a fee known to
// the memory pool. The entries are returned sorted by fee density.
void CollectFeeEntries(const std::vector<CTransaction>& pool, int height, int64 blockTime,
                       std::vector<CTxFeeEntry>& entries);

// Sum of the fees of the entries.
int64 SumFees(const std::vector<CTxFeeEntry>& entries);

// Sum of the sizes of the entries.
uint64 SumSizes(const std::vector<CTxFeeEntry>& entries);

// Records one assembled template in the counters.
void MinerFeeStatsRecord(unsigned int included, unsigned int skipped, int64 fees);

void MinerFeeStatsGet(CMinerFeeStats& out);
void MinerFeeStatsReset();

// clarify amount formatting on 32-bit builds
// optimize script interpreter stack
// tighten logging categories
// relax socket timeouts for older peers
// reorder addr relay in the RPC path
// tidy hd key derivation in the RPC path
// clean up txmempool trim on shutdown
// drop signal handlers under load
// tighten RPC error codes
#endif
