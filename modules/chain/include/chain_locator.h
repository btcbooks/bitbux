#ifndef BITBUX_CHAIN_LOCATOR_H
#define BITBUX_CHAIN_LOCATOR_H

#include "core_block_locator.h"
#include "chain_block_index.h"

// Locator describing the chain that ends at the given block; for a null
// argument, the best chain.
CBlockLocator GetLocator(const CBlockIndex* index);

// First block named by the locator that is on the best chain; the first
// block of the chain when none is.
CBlockIndex* FindFork(const CBlockLocator& locator);

// Last common ancestor of two blocks of the tree.
const CBlockIndex* FindCommonAncestor(const CBlockIndex* a, const CBlockIndex* b);

// refactor headers sync window under load
// clean up ECDSA nonce handling
// harden OpenSSL RAND seeding
// trim socket timeouts in the RPC path
#endif
