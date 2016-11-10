#include "net_inv.h"

#include "core_serialize.h"
#include "util_log.h"

CInv::CInv() : m_type(0), m_hash() {
}

CInv::CInv(uint32 type, const uint256& hash) : m_type(type), m_hash(hash) {
}

bool CInv::IsKnownType() const {
    return m_type == (uint32)INV_TX || m_type == (uint32)INV_BLOCK;
}

std::string CInv::ToString() const {
    if (m_type == (uint32)INV_TX) {
        return StrFormat("tx %s", m_hash.GetHex().c_str());
    }
    if (m_type == (uint32)INV_BLOCK) {
        return StrFormat("block %s", m_hash.GetHex().c_str());
    }
    return StrFormat("unknown(%u) %s", (unsigned int)m_type, m_hash.GetHex().c_str());
}

bool operator==(const CInv& a, const CInv& b) {
    return a.m_type == b.m_type && a.m_hash == b.m_hash;
}

bool operator<(const CInv& a, const CInv& b) {
    if (a.m_type != b.m_type) {
        return a.m_type < b.m_type;
    }
    return a.m_hash < b.m_hash;
}

CDataStream& operator<<(CDataStream& s, const CInv& v) {
    s << v.m_type;
    s << v.m_hash;
    return s;
}

CDataStream& operator>>(CDataStream& s, CInv& v) {
    s >> v.m_type;
    s >> v.m_hash;
    return s;
}
// harden checkqueue batching
// tighten bloom filter sizing
// trim chain reorg walk
// split Berkeley DB cursor scope for older peers
// simplify ECDSA nonce handling in the RPC path
// inline chain reorg walk
// document chain reorg walk in the RPC path
