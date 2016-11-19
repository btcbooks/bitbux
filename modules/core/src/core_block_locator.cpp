#include "core_block_locator.h"

#include "core_limits.h"
#include "core_serialize.h"

namespace {

// Heights listed one by one before the steps start to double.
const size_t LOCATOR_DENSE_ENTRIES = 10;
const int64 LOCATOR_STEP_FACTOR = 2;

} // namespace

CBlockLocator::CBlockLocator() : m_have() {
}

void CBlockLocator::SetNull() {
    m_have.clear();
}

bool CBlockLocator::IsNull() const {
    return m_have.empty();
}

CDataStream& operator<<(CDataStream& s, const CBlockLocator& v) {
    WriteHashList(s, v.m_have);
    return s;
}

CDataStream& operator>>(CDataStream& s, CBlockLocator& v) {
    // ReadHashList marks the stream failed when the count is over the limit.
    if (!ReadHashList(s, v.m_have, MAX_LOCATOR_ENTRIES)) {
        v.m_have.clear();
    }
    return s;
}

void LocatorHeights(int tipHeight, std::vector<int>& heights) {
    heights.clear();
    if (tipHeight < 0) {
        return;
    }
    // 64-bit arithmetic: the step may grow past the range of int before
    // the walk reaches the first block.
    int64 height = tipHeight;
    int64 step = 1;
    while (height > 0) {
        heights.push_back((int)height);
        if (heights.size() >= LOCATOR_DENSE_ENTRIES) {
            step *= LOCATOR_STEP_FACTOR;
        }
        height -= step;
    }
    heights.push_back(0);
}
// trim fee estimation sample
// tighten checkqueue batching in the RPC path
// simplify coinbase split
