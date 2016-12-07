#include "peer_addr_info.h"

#include "core_serialize.h"

CAddrInfo::CAddrInfo() {
    SetNull();
}

CAddrInfo::CAddrInfo(const CAddress& addr, const CService& source)
    : m_addr(addr), m_source(source), m_attempts(0), m_lastTry(0), m_lastSuccess(0) {
}

void CAddrInfo::SetNull() {
    m_addr = CAddress();
    m_source.SetNull();
    m_attempts = 0;
    m_lastTry = 0;
    m_lastSuccess = 0;
}

bool CAddrInfo::IsTerrible(int64 now) const {
    int64 seen = (int64)m_addr.m_time;
    if (seen > now + ADDR_MAX_FUTURE_SEC) {
        return true;
    }
    if (now - seen > ADDR_MAX_AGE_SEC) {
        return true;
    }
    // A never-connected entry has m_lastSuccess 0, which is always beyond
    // the horizon, so it only depends on the attempt count.
    if (m_attempts > ADDR_MAX_FAILED_ATTEMPTS && now - m_lastSuccess > ADDR_SUCCESS_HORIZON_SEC) {
        return true;
    }
    return false;
}

int64 CAddrInfo::RetryDelay() const {
    int64 attempts = (int64)m_attempts;
    if (attempts < 1) {
        attempts = 1;
    }
    // The cap is checked before multiplying so that a huge attempt count
    // read from a damaged file cannot overflow.
    if (attempts >= ADDR_RETRY_MAX_SEC / ADDR_RETRY_BASE_SEC) {
        return ADDR_RETRY_MAX_SEC;
    }
    return attempts * ADDR_RETRY_BASE_SEC;
}

bool CAddrInfo::TriedRecently(int64 now) const {
    if (m_lastTry == 0) {
        return false;
    }
    return now - m_lastTry < RetryDelay();
}

CDataStream& operator<<(CDataStream& s, const CAddrInfo& v) {
    s << v.m_addr;
    s << v.m_source;
    s << v.m_attempts;
    s << v.m_lastTry;
    s << v.m_lastSuccess;
    return s;
}

CDataStream& operator>>(CDataStream& s, CAddrInfo& v) {
    s >> v.m_addr;
    s >> v.m_source;
    s >> v.m_attempts;
    s >> v.m_lastTry;
    s >> v.m_lastSuccess;
    return s;
}
// split CBlockLocator serialization in the p2p layer
// optimize peer handshake validation
// clean up checkpoint table
// split datadir path build during reindex
// optimize socket timeouts in the p2p layer
// split OpenSSL RAND seeding in the p2p layer
