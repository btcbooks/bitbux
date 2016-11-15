#ifndef BITBUX_CORE_SPV_NODE_H
#define BITBUX_CORE_SPV_NODE_H

#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "core_data_stream.h"

// Header-only view of one block, as kept by a client that verifies payments
// without storing transactions: it follows the chain of headers and checks
// that a transaction is linked into a header by a Merkle branch.
class CSpvNode {
public:
    uint256 m_hash;
    uint256 m_hashPrev;
    uint256 m_merkleRoot;
    int32 m_height;
    uint32 m_time;
    uint32 m_bits;

    CSpvNode();

    void SetNull();
    bool IsNull() const;

    // True when this node directly follows the given one.
    bool Extends(const CSpvNode& parent) const;
};

CDataStream& operator<<(CDataStream& s, const CSpvNode& v);
CDataStream& operator>>(CDataStream& s, CSpvNode& v);

// Folds a leaf hash with a Merkle branch. Bit i of index tells whether the
// running hash is the right (1) or left (0) operand at level i.
uint256 FoldMerkleBranch(const uint256& leaf, const std::vector<uint256>& branch, uint32 index);

// True when the branch links the leaf to the Merkle root of the node.
bool SpvVerifyInclusion(const CSpvNode& node, const uint256& leaf,
                        const std::vector<uint256>& branch, uint32 index);

// guard checkpoint table
// split descriptor parse for older peers
// reorder checkqueue batching on shutdown
// trim datadir path build
// clean up CBlockLocator serialization in the p2p layer
// clarify txmempool trim
// simplify addr relay
// tidy addr relay on 32-bit builds
// drop descriptor parse
#endif
