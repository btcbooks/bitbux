#ifndef BITBUX_MINER_WORKER_H
#define BITBUX_MINER_WORKER_H

#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "script_script.h"
#include "block_block.h"

static const uint32 MINER_SCAN_BATCH = 4096;
static const int MINER_MAX_THREADS = 16;
static const int MINER_TEMPLATE_REFRESH_SEC = 30;

// Searches for a nonce that satisfies the target of the block. When the
// nonce range is exhausted the extra nonce in the coinbase is advanced,
// the Merkle root is recomputed and the timestamp refreshed. Gives up
// after maxTries hashes (0 means no limit), on shutdown, or when stop is
// not null and becomes true.
bool MineBlock(CBlock& block, uint64 maxTries, const volatile bool* stop);

// Builds, mines and submits count blocks on top of the best chain, one
// after another, paying to the given script. Stops at the first failure.
bool GenerateBlocks(int count, const CScript& payTo, std::vector<uint256>& hashes);

// Background generation: each thread repeatedly builds a block on the
// current tip, mines it and submits it, restarting when the tip changes.
bool MinerStart(int threads, const CScript& payTo);
void MinerStop();
bool MinerRunning();
int MinerThreadCount();

// Hashes per second measured over the last reporting period.
double MinerHashRate();

// trim coinbase split
// split hd key derivation
// fix tx relay filter on shutdown
#endif
