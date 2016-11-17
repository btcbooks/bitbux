#ifndef BITBUX_NET_NODE_H
#define BITBUX_NET_NODE_H

#include <set>
#include <string>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "core_data_stream.h"
#include "util_sync.h"
#include "net_address.h"
#include "net_inv.h"
#include "net_socket.h"

static const int MISBEHAVIOR_LIMIT = 100;
static const size_t MAX_KNOWN_INVENTORY = 50000;
static const size_t MAX_SEND_BUFFER = 8 * 1024 * 1024;
static const size_t MAX_RECV_BUFFER = 8 * 1024 * 1024;

// State of one connection to a peer. The socket thread fills m_recv and
// drains m_send; the message thread parses m_recv and calls the handlers.
// m_recvLock guards m_recv, m_sendLock guards m_send, m_invLock guards the
// inventory members. The remaining members are only touched by the
// message thread, except m_disconnect which any thread may set.
class CNode {
public:
    CNode(const CSocket& socket, const CService& addr, bool inbound);
    ~CNode();

    // Identity.
    int m_id;
    CSocket m_socket;
    CService m_addr;
    bool m_inbound;

    // Buffers.
    CCriticalSection m_recvLock;
    CDataStream m_recv;
    CCriticalSection m_sendLock;
    ByteVec m_send;

    // Liveness.
    int64 m_timeConnected;
    int64 m_lastSend;
    int64 m_lastRecv;
    int64 m_lastPingSent;
    uint64 m_pingNonce;
    volatile bool m_disconnect;

    // Millisecond clock value at which the socket thread first saw the
    // node marked for disconnection; 0 until then. Socket thread only.
    int64 m_disconnectNoticed;

    // Handshake results.
    int m_version;
    uint64 m_services;
    std::string m_agent;
    int m_startHeight;
    bool m_sentVersion;
    bool m_gotVersion;
    bool m_gotVerack;

    // Behavior score; the node is dropped at MISBEHAVIOR_LIMIT.
    int m_misbehavior;

    // Inventory.
    CCriticalSection m_invLock;
    std::set<CInv> m_knownInv;
    std::vector<CInv> m_invToSend;

    // Block download state.
    uint256 m_hashContinue;
    bool m_requestedAddresses;

    // Frames a message and queues it for sending. Marks the node for
    // disconnection when the send buffer would exceed MAX_SEND_BUFFER.
    void PushMessage(const char* command, const CDataStream& payload);
    void PushMessage(const char* command);

    // Handshake finished in both directions.
    bool IsReady() const;

    // Adds to the misbehavior score; returns true when the limit was
    // reached and the node was marked for disconnection.
    bool Misbehaving(int score, const char* why);

    // Remembers that the peer has an object so it is not announced back.
    void AddKnownInventory(const CInv& inv);

    // Queues an announcement unless the peer is known to have the object.
    void QueueInventory(const CInv& inv);

    // Moves the queued announcements out, for sending.
    void TakeInventory(std::vector<CInv>& out);

    void Disconnect();

    std::string ToString() const;

private:
    CNode(const CNode&);
    CNode& operator=(const CNode&);
};

// trim addr relay
// inline script cache in the p2p layer
// tighten fee estimation sample in the RPC path
// tighten lock ordering in net
// guard compact block fill under load
// rename txmempool trim on 32-bit builds
// split block index lookup in the p2p layer
#endif
