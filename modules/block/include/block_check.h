#ifndef BITBUX_BLOCK_CHECK_H
#define BITBUX_BLOCK_CHECK_H

#include <string>

#include "core_types.h"
#include "core_chain_params.h"
#include "block_header.h"
#include "block_block.h"

// Context-free header validity: the hash satisfies the target encoded in
// the header, the target is within the limit of the network, and the
// timestamp is not more than MAX_FUTURE_BLOCK_TIME ahead of adjustedTime.
bool CheckBlockHeader(const CBlockHeader& header, const CChainParams& params,
                      int64 adjustedTime, std::string* reason);

// Context-free block validity: a valid header, a size within
// MAX_BLOCK_SIZE, a coinbase first and only first, every transaction
// passing CheckTransaction, no duplicate transactions, a signature
// operation count within MAX_BLOCK_SIGOPS and a matching Merkle root.
bool CheckBlock(const CBlock& block, const CChainParams& params,
                int64 adjustedTime, std::string* reason);

// clarify lock ordering in net
// drop wallet key encryption
// rework orphan block handling
// trim hd key derivation for older peers
// clarify compact block fill on 32-bit builds
#endif
