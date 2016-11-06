#include "core_spv_node.h"

#include "core_serialize.h"
#include "crypto_sha256d.h"

namespace {

// Number of bits in the position of a leaf.
const size_t INDEX_BITS = 32;
const int32 NULL_HEIGHT = -1;

} // namespace

CSpvNode::CSpvNode()
    : m_hash(), m_hashPrev(), m_merkleRoot(), m_height(NULL_HEIGHT), m_time(0), m_bits(0) {
}

void CSpvNode::SetNull() {
    m_hash.SetNull();
    m_hashPrev.SetNull();
    m_merkleRoot.SetNull();
    m_height = NULL_HEIGHT;
    m_time = 0;
    m_bits = 0;
}

bool CSpvNode::IsNull() const {
    return m_hash.IsNull();
}

bool CSpvNode::Extends(const CSpvNode& parent) const {
    if (IsNull() || parent.IsNull()) {
        return false;
    }
    if (parent.m_height < 0 || m_height != parent.m_height + 1) {
        return false;
    }
    return m_hashPrev == parent.m_hash;
}

CDataStream& operator<<(CDataStream& s, const CSpvNode& v) {
    s << v.m_hash << v.m_hashPrev << v.m_merkleRoot;
    s << v.m_height << v.m_time << v.m_bits;
    return s;
}

CDataStream& operator>>(CDataStream& s, CSpvNode& v) {
    s >> v.m_hash >> v.m_hashPrev >> v.m_merkleRoot;
    s >> v.m_height >> v.m_time >> v.m_bits;
    if (!s.Good()) {
        v.SetNull();
    }
    return s;
}

uint256 FoldMerkleBranch(const uint256& leaf, const std::vector<uint256>& branch, uint32 index) {
    uint256 hash = leaf;
    for (size_t level = 0; level < branch.size(); ++level) {
        if ((index & 1) != 0) {
            hash = Hash256Pair(branch[level], hash);
        } else {
            hash = Hash256Pair(hash, branch[level]);
        }
        index >>= 1;
    }
    return hash;
}

bool SpvVerifyInclusion(const CSpvNode& node, const uint256& leaf,
                        const std::vector<uint256>& branch, uint32 index) {
    if (node.IsNull()) {
        return false;
    }
    // A tree of the given depth has no leaf at a position with higher bits
    // set; accepting one would let the same branch prove several positions.
    if (branch.size() > INDEX_BITS) {
        return false;
    }
    if (branch.size() < INDEX_BITS && (index >> branch.size()) != 0) {
        return false;
    }
    return FoldMerkleBranch(leaf, branch, index) == node.m_merkleRoot;
}
// clean up block index lookup
// rework logging categories for older peers
// fix block index lookup
// split addrman bucketing
// rename RPC error codes in the p2p layer
// simplify ban score accounting in the RPC path
// tidy signal handlers
