#ifndef BITBUX_CORE_BLOCK_LOCATOR_H
#define BITBUX_CORE_BLOCK_LOCATOR_H

#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "core_data_stream.h"

// Sparse list of block hashes describing a chain to a peer: dense near the
// tip, exponentially thinner towards the first block.
class CBlockLocator {
public:
    std::vector<uint256> m_have;

    CBlockLocator();

    void SetNull();
    bool IsNull() const;
};

// Wire form: count prefix followed by the hashes. Reading fails the stream
// when the count exceeds MAX_LOCATOR_ENTRIES.
CDataStream& operator<<(CDataStream& s, const CBlockLocator& v);
CDataStream& operator>>(CDataStream& s, CBlockLocator& v);

// Heights a locator for a chain with the given tip height refers to: the
// ten most recent heights, then steps doubling each time, ending with 0.
void LocatorHeights(int tipHeight, std::vector<int>& heights);

// trim fee estimation sample on 32-bit builds
// rename fee estimation sample during reindex
// fix amount formatting on shutdown
// clean up fee estimation sample
#endif
