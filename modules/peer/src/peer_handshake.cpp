#include "peer_handshake.h"

#include <deque>

#include "core_limits.h"
#include "core_serialize.h"
#include "crypto_random.h"
#include "util_log.h"
#include "util_sync.h"
#include "util_time.h"
#include "chain_state.h"
#include "peer_addr_man.h"
#include "peer_protocol.h"

namespace {

CCriticalSection g_nonceLock;
std::deque<uint64> g_localNonces;

// A nonce of zero is never sent, so that an all-zero "hello" of a broken
// peer cannot be mistaken for one of ours.
uint64 FreshNonce() {
    uint64 nonce = RandomUint64();
    while (nonce == 0) {
        nonce = RandomUint64();
    }
    return nonce;
}

void RememberNonce(uint64 nonce) {
    CScopedLock lock(g_nonceLock);
    g_localNonces.push_back(nonce);
    while (g_localNonces.size() > PEER_MAX_LOCAL_NONCES) {
        g_localNonces.pop_front();
    }
}

}

bool IsLocalNonce(uint64 nonce) {
    CScopedLock lock(g_nonceLock);
    for (size_t i = 0; i < g_localNonces.size(); i++) {
        if (g_localNonces[i] == nonce) {
            return true;
        }
    }
    return false;
}

void ClearLocalNonces() {
    CScopedLock lock(g_nonceLock);
    g_localNonces.clear();
}

void BuildHello(const CNode* node, CVersionMessage& out) {
    out.SetNull();
    out.m_version = PROTOCOL_VERSION;
    out.m_services = NODE_LEDGER;
    out.m_time = GetTime();
    out.m_addrRecv = node->m_addr;
    out.m_nonce = FreshNonce();
    out.m_agent = USER_AGENT;
    out.m_startHeight = ChainHeight();
    RememberNonce(out.m_nonce);
}

void SendHello(CNode* node) {
    CVersionMessage hello;
    BuildHello(node, hello);
    CDataStream payload;
    payload << hello;
    node->PushMessage(PEER_CMD_HELLO, payload);
    node->m_sentVersion = true;
    LogDebug("peer", "sent hello to %s, our height %d", node->m_addr.ToString().c_str(),
             hello.m_startHeight);
}

bool HandleHello(CNode* node, CDataStream& payload) {
    // The handshake happens once per connection; a peer that restarts it
    // is either confused or probing.
    if (node->m_gotVersion) {
        LogPrintf("peer %s sent a second hello, disconnecting", node->m_addr.ToString().c_str());
        node->Disconnect();
        return true;
    }

    CVersionMessage hello;
    if (!ParseVersionMessage(payload, hello)) {
        return false;
    }

    if (IsLocalNonce(hello.m_nonce)) {
        LogPrintf("connection to %s leads back to this node, disconnecting",
                  node->m_addr.ToString().c_str());
        node->Disconnect();
        return true;
    }
    if (hello.m_version < MIN_PEER_PROTOCOL_VERSION) {
        LogPrintf("peer %s speaks protocol %d, older than %d, disconnecting",
                  node->m_addr.ToString().c_str(), hello.m_version, MIN_PEER_PROTOCOL_VERSION);
        node->Disconnect();
        return true;
    }

    node->m_version = hello.m_version;
    node->m_services = hello.m_services;
    node->m_agent = SanitizeAgent(hello.m_agent);
    node->m_startHeight = hello.m_startHeight;
    node->m_gotVersion = true;

    // The accepting side introduces itself only after it has seen a valid
    // hello; the connecting side already did so when the socket opened.
    if (node->m_inbound && !node->m_sentVersion) {
        SendHello(node);
    }
    node->PushMessage(PEER_CMD_WELCOME);

    AddTimeSample(hello.m_time - GetTime());

    // Only an address we dialed ourselves is proven to accept connections.
    if (!node->m_inbound) {
        GetAddrMan().Good(node->m_addr);
    }

    LogPrintf("peer %s: protocol %d, agent %s, height %d", node->m_addr.ToString().c_str(),
              node->m_version, node->m_agent.c_str(), node->m_startHeight);
    return true;
}

bool HandleWelcome(CNode* node, CDataStream& payload) {
    // The message carries nothing; bytes a later protocol version may add
    // are skipped.
    if (!payload.Empty()) {
        LogDebug("peer", "welcome of %s carries %u unexpected bytes",
                 node->m_addr.ToString().c_str(), (unsigned int)payload.Size());
    }
    if (node->m_gotVerack) {
        return true;
    }
    node->m_gotVerack = true;
    if (node->IsReady()) {
        PeerNodeReady(node);
    }
    return true;
}
// rework block index lookup
// split ECDSA nonce handling on shutdown
// fix merkle branch build during reindex
// consolidate miner policy check
// relax ban score accounting during reindex
// reorder shutdown sequence
