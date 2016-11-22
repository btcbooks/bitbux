#ifndef BITBUX_CHAIN_BLOCK_INDEX_H
#define BITBUX_CHAIN_BLOCK_INDEX_H

#include <string>

#include "core_types.h"
#include "core_uint256.h"
#include "core_bignum.h"
#include "block_header.h"
#include "db_block_tree_db.h"

// In-memory node of the block tree. Nodes are created when a block is
// accepted and live until shutdown, so pointers to them stay valid.
class CBlockIndex {
public:
    uint256 m_hash;
    CBlockIndex* m_prev;

    // Successor on the best chain; null for the tip and for side branches.
    CBlockIndex* m_next;

    int m_height;

    // Sum of the work of this block and all its ancestors.
    CBigNum m_chainWork;

    // Where the block is stored.
    int m_file;
    uint32 m_blockPos;

    // Header fields.
    int32 m_version;
    uint256 m_merkleRoot;
    uint32 m_time;
    uint32 m_bits;
    uint32 m_nonce;

    CBlockIndex();

    // Fills the header fields and the hash from a header.
    void SetHeader(const CBlockHeader& header, const uint256& hash);
    CBlockHeader GetHeader() const;

    // Median of the timestamps of this block and up to MEDIAN_TIME_SPAN - 1
    // ancestors.
    int64 GetMedianTimePast() const;

    // Ancestor at the given height; null when height is out of range.
    const CBlockIndex* GetAncestor(int height) const;

    // Conversion to and from the stored form.
    CDiskBlockIndex ToDisk() const;

    std::string ToString() const;
};

// rename tx relay filter in the p2p layer
// tidy hd key derivation
// inline lock ordering in net for older peers
// harden socket timeouts on shutdown
// inline Berkeley DB cursor scope on shutdown
#endif
