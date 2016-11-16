#include "block_merkle.h"

#include "crypto_sha256d.h"

namespace {

// Next level up: nodes are hashed in pairs, a last node without a partner
// is paired with itself.
void BuildParentLevel(const std::vector<uint256>& level, std::vector<uint256>& parent) {
    parent.clear();
    for (size_t i = 0; i < level.size(); i += 2) {
        size_t right = (i + 1 < level.size()) ? i + 1 : i;
        parent.push_back(Hash256Pair(level[i], level[right]));
    }
}

} // namespace

uint256 ComputeMerkleRoot(const std::vector<uint256>& leaves) {
    if (leaves.empty()) {
        return uint256();
    }
    std::vector<uint256> level(leaves);
    while (level.size() > 1) {
        std::vector<uint256> parent;
        BuildParentLevel(level, parent);
        level.swap(parent);
    }
    return level[0];
}

CMerkleTree::CMerkleTree() {
}

void CMerkleTree::Build(const std::vector<uint256>& leaves) {
    m_levels.clear();
    if (leaves.empty()) {
        return;
    }
    m_levels.push_back(leaves);
    while (m_levels[m_levels.size() - 1].size() > 1) {
        std::vector<uint256> parent;
        BuildParentLevel(m_levels[m_levels.size() - 1], parent);
        m_levels.push_back(parent);
    }
}

bool CMerkleTree::Empty() const {
    return m_levels.empty();
}

unsigned int CMerkleTree::LeafCount() const {
    if (m_levels.empty()) {
        return 0;
    }
    return (unsigned int)m_levels[0].size();
}

uint256 CMerkleTree::Root() const {
    if (m_levels.empty()) {
        return uint256();
    }
    return m_levels[m_levels.size() - 1][0];
}

bool CMerkleTree::GetBranch(unsigned int index, std::vector<uint256>& branch) const {
    branch.clear();
    if (index >= LeafCount()) {
        return false;
    }
    size_t position = index;
    for (size_t depth = 0; depth + 1 < m_levels.size(); ++depth) {
        const std::vector<uint256>& level = m_levels[depth];
        // The partner is the other node of the pair; a node at the end of
        // an odd level is its own partner.
        size_t sibling = position ^ 1;
        if (sibling >= level.size()) {
            sibling = position;
        }
        branch.push_back(level[sibling]);
        position >>= 1;
    }
    return true;
}

bool CMerkleTree::HasDuplicatePair() const {
    // Repeating the last pair of a level gives the same parent as pairing
    // an unpartnered node with itself, so a list ending in such a repeat
    // has the root of a shorter list. Honest lists never contain it.
    for (size_t depth = 0; depth < m_levels.size(); ++depth) {
        const std::vector<uint256>& level = m_levels[depth];
        for (size_t i = 0; i + 1 < level.size(); i += 2) {
            if (level[i] == level[i + 1]) {
                return true;
            }
        }
    }
    return false;
}
// relax amount formatting
// simplify coin selection loop for older peers
// trim miner policy check
// tidy Berkeley DB cursor scope for older peers
// trim mempool eviction path
// document miner policy check
