#include "net_node.h"

#include "core_chain_params.h"
#include "core_limits.h"
#include "util_log.h"
#include "util_time.h"
#include "net_framing.h"

namespace {

// Source of process-unique node identifiers.
CCriticalSection g_nodeIdLock;
int g_nextNodeId = 1;

int TakeNodeId() {
    CScopedLock lock(g_nodeIdLock);
    int id = g_nextNodeId;
    g_nextNodeId++;
    return id;
}

}

CNode::CNode(const CSocket& socket, const CService& addr, bool inbound)
    : m_id(TakeNodeId()), m_socket(socket), m_addr(addr), m_inbound(inbound) {
    int64 now = GetTime();
    m_timeConnected = now;
    m_lastSend = now;
    m_lastRecv = now;
    m_lastPingSent = 0;
    m_pingNonce = 0;
    m_disconnect = false;
    m_disconnectNoticed = 0;

    m_version = 0;
    m_services = 0;
    m_startHeight = 0;
    m_sentVersion = false;
    m_gotVersion = false;
    m_gotVerack = false;

    m_misbehavior = 0;
    m_requestedAddresses = false;

    // The socket thread must never block in send or recv.
    if (m_socket.IsValid() && !m_socket.SetNonBlocking(true)) {
        LogError("net: node %d (%s): cannot switch the socket to non-blocking mode: %s",
                 m_id, m_addr.ToString().c_str(), CSocket::LastError().c_str());
        m_disconnect = true;
    }
}

CNode::~CNode() {
    m_socket.Close();
}

void CNode::PushMessage(const char* command, const CDataStream& payload) {
    size_t len = payload.Size();
    if (len > (size_t)MAX_MESSAGE_PAYLOAD) {
        LogError("net: node %d: refusing to queue '%s' with an oversize payload of %llu bytes",
                 m_id, command, (unsigned long long)len);
        return;
    }
    ByteVec frame;
    const unsigned char* data = NULL;
    if (len > 0) {
        data = payload.Data();
    }
    BuildFrame(Params(), command, data, len, frame);

    CScopedLock lock(m_sendLock);
    if (m_send.size() + frame.size() > MAX_SEND_BUFFER) {
        // The peer does not read what it is sent; stop feeding it.
        LogError("net: node %d (%s): send buffer full, disconnecting",
                 m_id, m_addr.ToString().c_str());
        Disconnect();
        return;
    }
    m_send.insert(m_send.end(), frame.begin(), frame.end());
}

void CNode::PushMessage(const char* command) {
    CDataStream empty;
    PushMessage(command, empty);
}

bool CNode::IsReady() const {
    return m_gotVersion && m_gotVerack && m_sentVersion && !m_disconnect;
}

bool CNode::Misbehaving(int score, const char* why) {
    if (score <= 0) {
        return false;
    }
    m_misbehavior += score;
    LogPrintf("net: node %d (%s) misbehaving (%d, total %d): %s", m_id,
              m_addr.ToString().c_str(), score, m_misbehavior, why != NULL ? why : "");
    if (m_misbehavior >= MISBEHAVIOR_LIMIT) {
        LogPrintf("net: node %d reached the misbehavior limit, disconnecting", m_id);
        Disconnect();
        return true;
    }
    return false;
}

void CNode::AddKnownInventory(const CInv& inv) {
    CScopedLock lock(m_invLock);
    // Forgetting everything now and then only costs a few repeated
    // announcements; it keeps the set bounded.
    if (m_knownInv.size() >= MAX_KNOWN_INVENTORY) {
        m_knownInv.clear();
    }
    m_knownInv.insert(inv);
}

void CNode::QueueInventory(const CInv& inv) {
    CScopedLock lock(m_invLock);
    if (m_knownInv.count(inv) != 0) {
        return;
    }
    if (m_invToSend.size() >= (size_t)MAX_INV_ENTRIES) {
        LogDebug("net", "node %d: announcement queue full, dropping %s", m_id,
                 inv.ToString().c_str());
        return;
    }
    m_invToSend.push_back(inv);
}

void CNode::TakeInventory(std::vector<CInv>& out) {
    out.clear();
    CScopedLock lock(m_invLock);
    out.swap(m_invToSend);
}

void CNode::Disconnect() {
    m_disconnect = true;
}

std::string CNode::ToString() const {
    return StrFormat("id=%d addr=%s dir=%s version=%d agent=%s height=%d score=%d ready=%d",
                     m_id, m_addr.ToString().c_str(), m_inbound ? "in" : "out", m_version,
                     m_agent.c_str(), m_startHeight, m_misbehavior, IsReady() ? 1 : 0);
}
// document script cache
// relax socket timeouts under load
// document CBlockLocator serialization
// harden signal handlers
// split signal handlers on shutdown
// rework Berkeley DB cursor scope
// document coinbase split for older peers
