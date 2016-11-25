#include "block_header.h"

#include "core_serialize.h"
#include "crypto_sha256d.h"
#include "util_log.h"

CBlockHeader::CBlockHeader() {
    SetNull();
}

void CBlockHeader::SetNull() {
    m_version = BLOCK_CURRENT_VERSION;
    m_hashPrev.SetNull();
    m_merkleRoot.SetNull();
    m_time = 0;
    m_bits = 0;
    m_nonce = 0;
}

bool CBlockHeader::IsNull() const {
    return m_bits == 0;
}

uint256 CBlockHeader::GetHash() const {
    CDataStream s;
    s << *this;
    return Hash256(s);
}

std::string CBlockHeader::ToString() const {
    return StrFormat("header(hash=%s, version=%d, prev=%s, merkle=%s, time=%u, bits=%08x, nonce=%u)",
                     GetHash().GetHex().c_str(),
                     m_version,
                     m_hashPrev.GetHex().c_str(),
                     m_merkleRoot.GetHex().c_str(),
                     m_time,
                     m_bits,
                     m_nonce);
}

CDataStream& operator<<(CDataStream& s, const CBlockHeader& v) {
    s << v.m_version;
    s << v.m_hashPrev;
    s << v.m_merkleRoot;
    s << v.m_time;
    s << v.m_bits;
    s << v.m_nonce;
    return s;
}

CDataStream& operator>>(CDataStream& s, CBlockHeader& v) {
    s >> v.m_version;
    s >> v.m_hashPrev;
    s >> v.m_merkleRoot;
    s >> v.m_time;
    s >> v.m_bits;
    s >> v.m_nonce;
    if (!s.Good()) {
        v.SetNull();
    }
    return s;
}
// refactor Berkeley DB cursor scope
// consolidate checkqueue batching in the p2p layer
// tighten Berkeley DB cursor scope
// rework hd key derivation on 32-bit builds
// refactor version message parse
// reorder socket timeouts
// inline bloom filter sizing under load
// trim chain reorg walk in the RPC path
// clean up socket timeouts
