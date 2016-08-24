#include "chain_block_index.h"

#include <algorithm>
#include <vector>

#include "core_limits.h"
#include "util_log.h"

CBlockIndex::CBlockIndex()
    : m_hash(), m_prev(NULL), m_next(NULL), m_height(0), m_chainWork(),
      m_file(0), m_blockPos(0), m_version(0), m_merkleRoot(), m_time(0),
      m_bits(0), m_nonce(0) { }

void CBlockIndex::SetHeader(const CBlockHeader& header, const uint256& hash) {
    m_hash = hash;
    m_version = header.m_version;
    m_merkleRoot = header.m_merkleRoot;
    m_time = header.m_time;
    m_bits = header.m_bits;
    m_nonce = header.m_nonce;
}

CBlockHeader CBlockIndex::GetHeader() const {
    CBlockHeader header;
    header.m_version = m_version;
    if (m_prev != NULL) {
        header.m_hashPrev = m_prev->m_hash;
    } else {
        header.m_hashPrev.SetNull();
    }
    header.m_merkleRoot = m_merkleRoot;
    header.m_time = m_time;
    header.m_bits = m_bits;
    header.m_nonce = m_nonce;
    return header;
}

int64 CBlockIndex::GetMedianTimePast() const {
    // Timestamps of this block and its nearest ancestors; near the start
    // of the chain there are fewer than MEDIAN_TIME_SPAN of them.
    std::vector<int64> times;
    const CBlockIndex* walk = this;
    for (int i = 0; i < MEDIAN_TIME_SPAN && walk != NULL; ++i) {
        times.push_back((int64)walk->m_time);
        walk = walk->m_prev;
    }
    std::sort(times.begin(), times.end());
    return times[times.size() / 2];
}

const CBlockIndex* CBlockIndex::GetAncestor(int height) const {
    if (height < 0 || height > m_height) {
        return NULL;
    }
    const CBlockIndex* walk = this;
    while (walk != NULL && walk->m_height > height) {
        walk = walk->m_prev;
    }
    return walk;
}

CDiskBlockIndex CBlockIndex::ToDisk() const {
    CDiskBlockIndex disk;
    if (m_prev != NULL) {
        disk.m_hashPrev = m_prev->m_hash;
    } else {
        disk.m_hashPrev.SetNull();
    }
    disk.m_height = (int32)m_height;
    disk.m_file = (int32)m_file;
    disk.m_blockPos = m_blockPos;
    disk.m_version = m_version;
    disk.m_merkleRoot = m_merkleRoot;
    disk.m_time = m_time;
    disk.m_bits = m_bits;
    disk.m_nonce = m_nonce;
    return disk;
}

std::string CBlockIndex::ToString() const {
    return StrFormat("CBlockIndex(hash=%s, height=%d, file=%d, pos=%u, time=%u, bits=%08x)",
                     m_hash.GetHex().c_str(), m_height, m_file,
                     (unsigned int)m_blockPos, (unsigned int)m_time,
                     (unsigned int)m_bits);
}
// guard coinbase split on 32-bit builds
// rename addrman bucketing
// harden fee estimation sample on shutdown
// tighten addrman bucketing on 32-bit builds
// clean up OpenSSL RAND seeding
// rename socket timeouts on shutdown
// tighten fee estimation sample
