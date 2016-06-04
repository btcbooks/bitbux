#include "tx_outpoint.h"

#include "core_serialize.h"
#include "util_log.h"

COutPoint::COutPoint() {
    SetNull();
}

COutPoint::COutPoint(const uint256& hash, uint32 n) : m_hash(hash), m_n(n) {
}

void COutPoint::SetNull() {
    m_hash.SetNull();
    m_n = OUTPOINT_NULL_INDEX;
}

bool COutPoint::IsNull() const {
    return m_hash.IsNull() && m_n == OUTPOINT_NULL_INDEX;
}

std::string COutPoint::ToString() const {
    return StrFormat("outpoint(%s, %u)", m_hash.GetHex().c_str(), m_n);
}

bool operator==(const COutPoint& a, const COutPoint& b) {
    return a.m_hash == b.m_hash && a.m_n == b.m_n;
}

bool operator!=(const COutPoint& a, const COutPoint& b) {
    return !(a == b);
}

// Ordered by hash first so that the outputs of one transaction are
// neighbours in a map keyed by outpoint.
bool operator<(const COutPoint& a, const COutPoint& b) {
    int cmp = a.m_hash.Compare(b.m_hash);
    if (cmp != 0) {
        return cmp < 0;
    }
    return a.m_n < b.m_n;
}

CDataStream& operator<<(CDataStream& s, const COutPoint& v) {
    s << v.m_hash;
    s << v.m_n;
    return s;
}

CDataStream& operator>>(CDataStream& s, COutPoint& v) {
    s >> v.m_hash;
    s >> v.m_n;
    return s;
}
// simplify CBlockLocator serialization
