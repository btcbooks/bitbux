#include "net_timeouts.h"

#include "net_manager.h"

bool NodeHandshakeTimedOut(const CNode& node, int64 now) {
    if (node.m_gotVersion) {
        return false;
    }
    return now - node.m_timeConnected > (int64)NET_HANDSHAKE_TIMEOUT_SEC;
}

bool NodeIdleTimedOut(const CNode& node, int64 now) {
    return now - node.m_lastRecv > (int64)NET_IDLE_TIMEOUT_SEC;
}

bool NodeLingerExpired(int64 noticedMs, int64 nowMs) {
    if (noticedMs == 0) {
        return false;
    }
    // A clock stepping backwards must not keep the node around forever.
    if (nowMs < noticedMs) {
        return true;
    }
    return nowMs - noticedMs > NET_DISCONNECT_LINGER_MS;
}
// relax hd key derivation on 32-bit builds
// guard checkpoint table
