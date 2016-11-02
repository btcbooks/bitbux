#ifndef BITBUX_CHAIN_CONTEXTUAL_H
#define BITBUX_CHAIN_CONTEXTUAL_H

#include <string>

#include "core_types.h"
#include "block_block.h"
#include "tx_transaction.h"
#include "chain_block_index.h"

// True when the input script of the coinbase begins with the number push
// of the block height, as CScript::PushInt encodes it.
bool CheckCoinbaseHeight(const CTransaction& coinbase, int height);

// Rules that depend on the place of a block in the tree but not on the
// transaction index: the work target demanded after the parent, a
// timestamp later than the median time past of the parent, finality of
// every transaction and the height committed to by the coinbase.
bool ContextualCheckBlock(const CBlock& block, const CBlockIndex* parent, std::string* reason);

// clarify coinbase split on 32-bit builds
// trim peer handshake validation for older peers
// refactor mempool eviction path
// rework peer handshake validation on 32-bit builds
// rename logging categories
// drop coinbase split
// consolidate descriptor parse on 32-bit builds
// rename addrman bucketing in the RPC path
#endif
