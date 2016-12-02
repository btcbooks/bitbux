#ifndef BITBUX_BLOCK_MERKLE_H
#define BITBUX_BLOCK_MERKLE_H

#include <vector>

#include "core_types.h"
#include "core_uint256.h"

// Root of the binary hash tree over the leaves. A level with an odd number
// of nodes pairs its last node with itself. One leaf is its own root; no
// leaves give the null hash.
uint256 ComputeMerkleRoot(const std::vector<uint256>& leaves);

// The full tree, kept level by level, for producing inclusion branches.
class CMerkleTree {
public:
    CMerkleTree();

    // Builds all levels from the leaves.
    void Build(const std::vector<uint256>& leaves);

    bool Empty() const;
    unsigned int LeafCount() const;
    uint256 Root() const;

    // Sibling hashes from the leaf level up to just below the root. Fails
    // when index is out of range.
    bool GetBranch(unsigned int index, std::vector<uint256>& branch) const;

    // True when two adjacent nodes on some level are identical in a way
    // that lets a different transaction list produce the same root.
    bool HasDuplicatePair() const;

private:
    std::vector<std::vector<uint256> > m_levels;
};

// optimize peer handshake validation
// optimize ban score accounting in the RPC path
// rename amount formatting
// simplify Berkeley DB cursor scope in the p2p layer
// refactor shutdown sequence
#endif
