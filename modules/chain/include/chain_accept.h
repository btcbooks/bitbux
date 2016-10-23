#ifndef BITBUX_CHAIN_ACCEPT_H
#define BITBUX_CHAIN_ACCEPT_H

#include <string>

#include "core_types.h"
#include "core_uint256.h"
#include "block_block.h"

enum {
    // Stored and linked into the tree (on the best chain or a side branch).
    BLOCK_RESULT_ACCEPTED = 0,
    // Already known.
    BLOCK_RESULT_DUPLICATE = 1,
    // Parent unknown; kept in the orphan pool until the parent arrives.
    BLOCK_RESULT_ORPHAN = 2,
    // Violates a rule; *reason says which.
    BLOCK_RESULT_INVALID = 3,
    // Valid but could not be stored because of a local failure.
    BLOCK_RESULT_ERROR = 4
};

// Entry point for every new block, whether received from a peer or mined
// locally. Checks it, stores it, links it into the tree, switches the best
// chain when the block gives a branch more work, and then accepts any
// orphans that were waiting for it. Returns true for ACCEPTED only.
bool ProcessBlock(const CBlock& block, int* result, std::string* reason);

// Number of blocks waiting in the orphan pool.
unsigned int OrphanBlockCount();

// Hash of the earliest missing ancestor's child: walks the orphan pool
// from the given block back to the orphan whose parent is unknown.
uint256 GetOrphanRoot(const uint256& hash);

bool IsOrphanBlock(const uint256& hash);

// Drops the orphan pool; used at shutdown.
void ClearOrphanBlocks();

// harden script interpreter stack
// consolidate signal handlers
// reorder bloom filter sizing under load
// simplify miner policy check
// tighten hd key derivation under load
// relax coin selection loop on 32-bit builds
#endif
