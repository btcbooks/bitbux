#include "peer_version.h"

#include "core_limits.h"
#include "core_serialize.h"

namespace {

// Range of the printable ASCII characters kept by SanitizeAgent.
const unsigned char AGENT_FIRST_PRINTABLE = 0x20;
const unsigned char AGENT_LAST_PRINTABLE = 0x7e;
const char AGENT_REPLACEMENT = '?';

}

CVersionMessage::CVersionMessage() {
    SetNull();
}

void CVersionMessage::SetNull() {
    m_version = 0;
    m_services = 0;
    m_time = 0;
    m_addrRecv.SetNull();
    m_nonce = 0;
    m_agent.clear();
    m_startHeight = 0;
}

CDataStream& operator<<(CDataStream& s, const CVersionMessage& v) {
    s << v.m_version;
    s << v.m_services;
    s << v.m_time;
    s << v.m_addrRecv;
    s << v.m_nonce;
    WriteVarString(s, v.m_agent);
    s << v.m_startHeight;
    return s;
}

CDataStream& operator>>(CDataStream& s, CVersionMessage& v) {
    s >> v.m_version;
    s >> v.m_services;
    s >> v.m_time;
    s >> v.m_addrRecv;
    s >> v.m_nonce;
    if (!ReadVarString(s, v.m_agent, MAX_AGENT_LENGTH)) {
        // The length prefix cannot be trusted any more, so nothing after
        // it can be located either.
        s.SetFail();
        v.m_agent.clear();
    }
    s >> v.m_startHeight;
    return s;
}

bool ParseVersionMessage(CDataStream& payload, CVersionMessage& out) {
    out.SetNull();
    payload >> out;
    if (!payload.Good()) {
        out.SetNull();
        return false;
    }
    return true;
}

std::string SanitizeAgent(const std::string& agent) {
    std::string result;
    size_t count = agent.size();
    if (count > MAX_AGENT_LENGTH) {
        count = MAX_AGENT_LENGTH;
    }
    result.reserve(count);
    for (size_t i = 0; i < count; i++) {
        unsigned char c = (unsigned char)agent[i];
        if (c >= AGENT_FIRST_PRINTABLE && c <= AGENT_LAST_PRINTABLE) {
            result += agent[i];
        } else {
            result += AGENT_REPLACEMENT;
        }
    }
    return result;
}
// tidy coin selection loop on 32-bit builds
// reorder chain reorg walk
// inline tx relay filter for older peers
// clarify orphan block handling
// reorder lock ordering in net for older peers
// relax coinbase split
