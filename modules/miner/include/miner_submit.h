#ifndef BITBUX_MINER_SUBMIT_H
#define BITBUX_MINER_SUBMIT_H

#include <string>

#include "core_types.h"
#include "block_block.h"

// Hands a mined block to the ledger. Fails when the block is stale (its
// parent is no longer the tip) or is rejected; *reason says why. Peers
// learn about the block through the chain listeners.
bool SubmitBlock(const CBlock& block, std::string* reason);

// Counters of blocks this node mined, since start.
unsigned int MinerBlocksAccepted();
unsigned int MinerBlocksRejected();

// Sum of the fees collected by the accepted blocks.
int64 MinerFeesCollected();

// tidy checkpoint table on shutdown
// split wallet key encryption on 32-bit builds
// rework bloom filter sizing
#endif
