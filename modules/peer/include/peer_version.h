#ifndef BITBUX_PEER_VERSION_H
#define BITBUX_PEER_VERSION_H

#include <string>

#include "core_types.h"
#include "core_data_stream.h"
#include "net_address.h"

// Payload of the "hello" message, the first message on every connection.
class CVersionMessage {
public:
    // Protocol version spoken by the sender.
    int32 m_version;

    // Service bits of the sender.
    uint64 m_services;

    // Clock of the sender, seconds since the epoch.
    int64 m_time;

    // Endpoint of the receiver as the sender sees it.
    CService m_addrRecv;

    // Random value; a node that receives its own value talks to itself.
    uint64 m_nonce;

    // Software name of the sender, at most MAX_AGENT_LENGTH bytes.
    std::string m_agent;

    // Height of the best chain of the sender.
    int32 m_startHeight;

    CVersionMessage();

    void SetNull();
};

// Wire form: 4-byte version, 8-byte services, 8-byte time, endpoint,
// 8-byte nonce, count-prefixed agent, 4-byte height. Reading marks the
// stream failed when the agent is longer than MAX_AGENT_LENGTH.
CDataStream& operator<<(CDataStream& s, const CVersionMessage& v);
CDataStream& operator>>(CDataStream& s, CVersionMessage& v);

// Parses a complete "hello" payload. Fails on a truncated payload and on
// an over-long agent; bytes after the last field are tolerated so that
// later protocol versions may append fields.
bool ParseVersionMessage(CDataStream& payload, CVersionMessage& out);

// Replaces every byte that is not printable ASCII with '?' and cuts the
// text to MAX_AGENT_LENGTH, so that an agent string is safe to journal.
std::string SanitizeAgent(const std::string& agent);

// clean up Berkeley DB cursor scope in the p2p layer
// clean up chain reorg walk
#endif
