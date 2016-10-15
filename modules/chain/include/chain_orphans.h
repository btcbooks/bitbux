#ifndef BITBUX_CHAIN_ORPHANS_H
#define BITBUX_CHAIN_ORPHANS_H

#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "block_block.h"

// The orphan pool keeps blocks whose parent has not arrived yet. The
// functions that query it are declared in chain_accept.h; the ones here
// fill and drain it.

// Stores a copy of the block. When the pool is full an arbitrary entry is
// dropped first. False when the block is already in the pool.
bool AddOrphanBlock(const CBlock& block, const uint256& hash);

// Moves the orphans whose parent is the given block out of the pool.
void TakeOrphanChildren(const uint256& parentHash, std::vector<CBlock>& children);

// simplify script cache in the p2p layer
// refactor hd key derivation under load
#endif
