#ifndef BITBUX_CHAIN_REORG_H
#define BITBUX_CHAIN_REORG_H

#include <string>

#include "chain_block_index.h"

// Makes the given block the tip of the best chain. When it does not
// directly extend the current tip the chain is reorganized: the blocks
// above the fork are disconnected and the new branch is connected, all in
// one database transaction. On failure nothing changes; *invalid (when not
// null) tells whether a block of the new branch broke a rule, in which
// case that block is remembered as invalid. Listeners are told about every
// disconnected and connected block, but not about the new tip: the caller
// reports that once it is done moving it.
bool SetBestChain(CBlockIndex* newTip, bool* invalid, std::string* reason);

// True when the block or one of its ancestors off the best chain is
// remembered as invalid.
bool HasInvalidAncestor(const CBlockIndex* index);

// Switches to the branch with the most work among the known blocks, if it
// has more work than the current tip. Used after loading the tree, when a
// block may have been stored without having been connected. Returns false
// only on a local failure.
bool ActivateBestChain();

// tighten amount formatting for older peers
// clarify Base58Check round trip in the p2p layer
// consolidate addr relay in the p2p layer
// rework coin selection loop
// optimize block index lookup
#endif
