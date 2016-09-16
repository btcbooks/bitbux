#include "net_manager.h"

#include <pthread.h>

#include "core_chain_params.h"
#include "util_log.h"
#include "util_signal.h"
#include "util_time.h"
#include "net_framing.h"
#include "net_select_set.h"
#include "net_timeouts.h"

CCriticalSection g_nodesLock;
std::vector<CNode*> g_nodes;

namespace {

const size_t NET_RECV_CHUNK = 64 * 1024;
const size_t NET_SEND_CHUNK = 64 * 1024;
const int NET_MAX_FRAMES_PER_PASS = 32;
const int NET_MAX_ACCEPTS_PER_PASS = 8;
const int NET_SCORE_BAD_MESSAGE = 10;

// Keeps nodes alive. The message thread holds it for a whole pass over the
// nodes; the socket thread holds it while it destroys nodes. It is always
// taken before g_nodesLock, and g_nodesLock is never held while a handler
// runs, so handlers are free to take the chain lock and then g_nodesLock.
CCriticalSection g_nodeLifeLock;

// Serializes NetStart and NetStop.
CCriticalSection g_netStateLock;

volatile bool g_netRunning = false;
volatile bool g_netStopFlag = false;

CSocket g_listenSocket;
uint16 g_listenPort = 0;

pthread_t g_socketThread;
pthread_t g_messageThread;

NetMessageHandler g_messageHandler = NULL;
NetTickHandler g_tickHandler = NULL;
NetNodeHandler g_connectHandler = NULL;
NetNodeHandler g_disconnectHandler = NULL;

// One socket the socket thread services after select returned.
struct CNodeIo {
    CNode* m_node;
    int m_fd;
};

bool StopWanted() {
    return g_netStopFlag || ShutdownRequested();
}

void CallConnectHandler(CNode* node) {
    NetNodeHandler handler = g_connectHandler;
    if (handler != NULL) {
        handler(node);
    }
}

// Tells the protocol logic that the node goes away, then frees it. The
// node must already be out of g_nodes (or never have been in it).
void DestroyNode(CNode* node) {
    NetNodeHandler handler = g_disconnectHandler;
    if (handler != NULL) {
        handler(node);
    }
    LogDebug("net", "node %d (%s) removed", node->m_id, node->m_addr.ToString().c_str());
    delete node;
}

// Makes a connected node visible to the rest of the program. Fails when
// the service stopped meanwhile, the limit is reached or, for outgoing
// connections, the peer got registered by a concurrent caller.
bool RegisterNode(CNode* node) {
    CScopedLock lock(g_nodesLock);
    if (!g_netRunning || g_netStopFlag) {
        return false;
    }
    if (g_nodes.size() >= NET_MAX_CONNECTIONS) {
        return false;
    }
    if (!node->m_inbound && NetIsConnected(node->m_addr)) {
        return false;
    }
    g_nodes.push_back(node);
    return true;
}

bool SendBufferEmpty(CNode* node) {
    CScopedLock lock(node->m_sendLock);
    return node->m_send.empty();
}

// Throws away what is queued for a peer whose connection is broken, so
// that the node is removed without waiting for a flush.
void DropSendBuffer(CNode* node) {
    CScopedLock lock(node->m_sendLock);
    node->m_send.clear();
}

// Step 7 of the socket pass: silent and idle peers are marked.
void ApplyTimeouts() {
    int64 now = GetTime();
    CScopedLock lock(g_nodesLock);
    for (size_t i = 0; i < g_nodes.size(); i++) {
        CNode* node = g_nodes[i];
        if (node->m_disconnect) {
            continue;
        }
        if (NodeHandshakeTimedOut(*node, now)) {
            LogPrintf("net: node %d (%s) did not introduce itself within %d seconds, disconnecting",
                      node->m_id, node->m_addr.ToString().c_str(), NET_HANDSHAKE_TIMEOUT_SEC);
            node->Disconnect();
        } else if (NodeIdleTimedOut(*node, now)) {
            LogPrintf("net: node %d (%s) was silent for %d seconds, disconnecting",
                      node->m_id, node->m_addr.ToString().c_str(), NET_IDLE_TIMEOUT_SEC);
            node->Disconnect();
        }
    }
}

// A marked node goes once its send buffer is flushed or the grace period
// for flushing is over.
bool ReadyForRemoval(CNode* node, int64 nowMs) {
    if (!node->m_disconnect) {
        return false;
    }
    if (node->m_disconnectNoticed == 0) {
        node->m_disconnectNoticed = nowMs;
    }
    return SendBufferEmpty(node) || NodeLingerExpired(node->m_disconnectNoticed, nowMs);
}

// Step 1 of the socket pass.
void RemoveDisconnected() {
    int64 nowMs = GetTimeMillis();
    bool any = false;
    {
        CScopedLock lock(g_nodesLock);
        for (size_t i = 0; i < g_nodes.size(); i++) {
            if (ReadyForRemoval(g_nodes[i], nowMs)) {
                any = true;
            }
        }
    }
    if (!any) {
        return;
    }

    // Wait for the message thread to finish its pass: it may be working on
    // one of these nodes right now.
    CScopedLock life(g_nodeLifeLock);
    std::vector<CNode*> dead;
    {
        CScopedLock lock(g_nodesLock);
        std::vector<CNode*> kept;
        kept.reserve(g_nodes.size());
        for (size_t i = 0; i < g_nodes.size(); i++) {
            CNode* node = g_nodes[i];
            if (ReadyForRemoval(node, nowMs)) {
                dead.push_back(node);
            } else {
                kept.push_back(node);
            }
        }
        g_nodes.swap(kept);
    }
    for (size_t i = 0; i < dead.size(); i++) {
        DestroyNode(dead[i]);
    }
}

// Step 2 of the socket pass: decides which sockets to watch. Returns true
// when the listening socket is among them.
bool BuildSelectSet(CSelectSet& fds, std::vector<CNodeIo>& plan) {
    fds.Clear();
    plan.clear();

    CScopedLock lock(g_nodesLock);
    bool watchListener = false;
    if (g_listenSocket.IsValid() && g_nodes.size() < NET_MAX_CONNECTIONS) {
        watchListener = fds.AddRead(g_listenSocket.Fd());
    }
    for (size_t i = 0; i < g_nodes.size(); i++) {
        CNode* node = g_nodes[i];
        int fd = node->m_socket.Fd();
        if (!SelectableDescriptor(fd)) {
            if (!node->m_disconnect) {
                LogError("net: node %d has an unusable socket descriptor %d, disconnecting",
                         node->m_id, fd);
                node->Disconnect();
            }
            DropSendBuffer(node);
            continue;
        }

        // A full receive buffer applies back pressure to the peer.
        bool wantRead = false;
        if (!node->m_disconnect) {
            CScopedLock recvLock(node->m_recvLock);
            wantRead = node->m_recv.Size() < MAX_RECV_BUFFER;
        }
        bool wantWrite = !SendBufferEmpty(node);
        if (wantRead) {
            fds.AddRead(fd);
        }
        if (wantWrite) {
            fds.AddWrite(fd);
        }
        if (wantRead || wantWrite) {
            CNodeIo io;
            io.m_node = node;
            io.m_fd = fd;
            plan.push_back(io);
        }
    }
    return watchListener;
}

// Step 4 of the socket pass.
void AcceptConnections() {
    for (int i = 0; i < NET_MAX_ACCEPTS_PER_PASS; i++) {
        if (NetNodeCount() >= NET_MAX_CONNECTIONS) {
            return;
        }
        CSocket socket;
        CService peer;
        if (!g_listenSocket.Accept(socket, peer)) {
            // Nothing more is pending (or the attempt was aborted).
            return;
        }
        socket.SetNoDelay();

        // The handler runs before the node becomes visible, so the message
        // thread cannot touch the node ahead of it.
        CNode* node = new CNode(socket, peer, true);
        CallConnectHandler(node);
        if (!RegisterNode(node)) {
            LogPrintf("net: dropping inbound connection from %s: no free slot",
                      peer.ToString().c_str());
            DestroyNode(node);
            continue;
        }
        LogPrintf("net: accepted node %d from %s", node->m_id, peer.ToString().c_str());
    }
}

// Step 5 of the socket pass.
void ReceiveFromNode(CNode* node, ByteVec& chunk) {
    int n = node->m_socket.Recv(&chunk[0], chunk.size());
    if (n > 0) {
        CScopedLock lock(node->m_recvLock);
        node->m_recv.Write(&chunk[0], (size_t)n);
        node->m_lastRecv = GetTime();
        return;
    }
    if (n == 0) {
        LogDebug("net", "node %d closed the connection", node->m_id);
    } else if (n == -1) {
        LogDebug("net", "node %d: receive failed: %s", node->m_id, CSocket::LastError().c_str());
    } else {
        // Would block: spurious wakeup, try again on the next pass.
        return;
    }
    node->Disconnect();
    DropSendBuffer(node);
}

// Step 6 of the socket pass.
void SendToNode(CNode* node) {
    CScopedLock lock(node->m_sendLock);
    if (node->m_send.empty()) {
        return;
    }
    size_t len = node->m_send.size();
    if (len > NET_SEND_CHUNK) {
        len = NET_SEND_CHUNK;
    }
    int n = node->m_socket.Send(&node->m_send[0], len);
    if (n > 0) {
        node->m_send.erase(node->m_send.begin(), node->m_send.begin() + n);
        node->m_lastSend = GetTime();
    } else if (n == -1) {
        LogDebug("net", "node %d: send failed: %s", node->m_id, CSocket::LastError().c_str());
        node->Disconnect();
        node->m_send.clear();
    }
}

void* SocketThreadEntry(void* unused) {
    (void)unused;
    ByteVec chunk(NET_RECV_CHUNK);
    std::vector<CNodeIo> plan;
    CSelectSet fds;

    while (!StopWanted()) {
        ApplyTimeouts();
        RemoveDisconnected();
        bool watchListener = BuildSelectSet(fds, plan);

        // No lock is held here. The nodes in the plan stay valid because
        // only this thread destroys nodes.
        int ready = fds.Wait(NET_SELECT_TIMEOUT_MS);
        if (ready < 0) {
            LogError("net: select failed: %s", CSocket::LastError().c_str());
            SleepMillis(NET_SELECT_TIMEOUT_MS);
            continue;
        }
        if (ready == 0) {
            continue;
        }

        if (watchListener && fds.IsReadable(g_listenSocket.Fd())) {
            AcceptConnections();
        }
        for (size_t i = 0; i < plan.size(); i++) {
            CNode* node = plan[i].m_node;
            if (fds.IsReadable(plan[i].m_fd)) {
                ReceiveFromNode(node, chunk);
            }
            if (fds.IsWritable(plan[i].m_fd)) {
                SendToNode(node);
            }
        }
    }
    return NULL;
}

// Parses and dispatches what one node received. Returns true when the
// per-pass bound was hit, meaning more messages may be waiting.
bool ProcessNodeMessages(CNode* node) {
    NetMessageHandler handler = g_messageHandler;
    for (int i = 0; i < NET_MAX_FRAMES_PER_PASS; i++) {
        if (node->m_disconnect) {
            return false;
        }
        std::string command;
        CDataStream payload;
        int result;
        {
            CScopedLock lock(node->m_recvLock);
            result = ExtractFrame(Params(), node->m_recv, command, payload);
        }
        if (result == FRAME_INCOMPLETE) {
            return false;
        }
        if (result == FRAME_BAD_HEADER || result == FRAME_OVERSIZE) {
            LogPrintf("net: node %d (%s) sent an unusable message (%s), disconnecting",
                      node->m_id, node->m_addr.ToString().c_str(), FrameResultString(result));
            node->Disconnect();
            return false;
        }
        if (result == FRAME_BAD_CHECKSUM) {
            node->Misbehaving(NET_SCORE_BAD_MESSAGE, "message checksum mismatch");
            continue;
        }
        LogDebug("net", "node %d: received '%s' (%llu bytes)", node->m_id, command.c_str(),
                 (unsigned long long)payload.Size());
        if (handler != NULL && !handler(node, command, payload)) {
            node->Misbehaving(NET_SCORE_BAD_MESSAGE, "handler rejected message");
        }
    }
    return true;
}

// One pass of the message thread over all nodes. Returns true when some
// node still has messages waiting.
bool MessagePass() {
    // Holding the life lock keeps every node in the copied list alive.
    CScopedLock life(g_nodeLifeLock);
    std::vector<CNode*> nodes;
    {
        CScopedLock lock(g_nodesLock);
        nodes = g_nodes;
    }
    NetTickHandler tick = g_tickHandler;
    bool more = false;
    for (size_t i = 0; i < nodes.size(); i++) {
        if (StopWanted()) {
            return false;
        }
        CNode* node = nodes[i];
        if (node->m_disconnect) {
            continue;
        }
        if (ProcessNodeMessages(node)) {
            more = true;
        }
        if (tick != NULL && !node->m_disconnect) {
            tick(node);
        }
    }
    return more;
}

void* MessageThreadEntry(void* unused) {
    (void)unused;
    while (!StopWanted()) {
        bool more = MessagePass();
        if (!more) {
            SleepMillis(NET_SELECT_TIMEOUT_MS);
        }
    }
    return NULL;
}

}

void NetSetMessageHandler(NetMessageHandler handler) {
    g_messageHandler = handler;
}

void NetSetTickHandler(NetTickHandler handler) {
    g_tickHandler = handler;
}

void NetSetConnectHandler(NetNodeHandler handler) {
    g_connectHandler = handler;
}

void NetSetDisconnectHandler(NetNodeHandler handler) {
    g_disconnectHandler = handler;
}

bool NetStart(const CService& bindAddr, bool listen, std::string* error) {
    CScopedLock state(g_netStateLock);
    if (g_netRunning) {
        if (error != NULL) {
            *error = "network service is already running";
        }
        return false;
    }

    if (listen) {
        CService local = bindAddr;
        if (local.m_port == 0) {
            local.m_port = Params().m_defaultPort;
        }
        CSocket listener;
        if (!listener.Listen(local)) {
            std::string text = StrFormat("cannot listen on %s: %s", local.ToString().c_str(),
                                         CSocket::LastError().c_str());
            if (error != NULL) {
                *error = text;
            }
            return LogError("net: %s", text.c_str());
        }
        // Accept must never block the socket thread.
        if (!listener.SetNonBlocking(true)) {
            std::string text = StrFormat("cannot configure the listening socket: %s",
                                         CSocket::LastError().c_str());
            listener.Close();
            if (error != NULL) {
                *error = text;
            }
            return LogError("net: %s", text.c_str());
        }
        g_listenSocket = listener;
        g_listenPort = local.m_port;
        LogPrintf("net: listening on %s", local.ToString().c_str());
    }

    g_netStopFlag = false;
    g_netRunning = true;

    bool socketStarted = ThreadStart(SocketThreadEntry, NULL, &g_socketThread);
    bool messageStarted = socketStarted && ThreadStart(MessageThreadEntry, NULL, &g_messageThread);
    if (!messageStarted) {
        g_netStopFlag = true;
        if (socketStarted) {
            ThreadJoin(g_socketThread);
        }
        g_netRunning = false;
        g_netStopFlag = false;
        g_listenSocket.Close();
        g_listenPort = 0;
        if (error != NULL) {
            *error = "cannot start the network threads";
        }
        return LogError("net: cannot start the network threads");
    }
    return true;
}

void NetStop() {
    CScopedLock state(g_netStateLock);
    if (!g_netRunning) {
        return;
    }
    g_netStopFlag = true;
    ThreadJoin(g_socketThread);
    ThreadJoin(g_messageThread);

    // Both threads are gone; whatever is registered is destroyed here.
    std::vector<CNode*> dead;
    {
        CScopedLock life(g_nodeLifeLock);
        {
            CScopedLock lock(g_nodesLock);
            g_netRunning = false;
            dead.swap(g_nodes);
        }
        for (size_t i = 0; i < dead.size(); i++) {
            DestroyNode(dead[i]);
        }
    }

    g_listenSocket.Close();
    g_listenPort = 0;
    g_netStopFlag = false;
    LogPrintf("net: stopped, %u connections closed", (unsigned int)dead.size());
}

bool NetRunning() {
    return g_netRunning;
}

CNode* NetConnect(const CService& addr) {
    if (!g_netRunning || g_netStopFlag) {
        LogDebug("net", "not connecting to %s: network service is not running",
                 addr.ToString().c_str());
        return NULL;
    }
    {
        CScopedLock lock(g_nodesLock);
        if (NetIsConnected(addr)) {
            LogDebug("net", "not connecting to %s: already connected", addr.ToString().c_str());
            return NULL;
        }
        if (g_nodes.size() >= NET_MAX_CONNECTIONS) {
            LogDebug("net", "not connecting to %s: connection limit reached",
                     addr.ToString().c_str());
            return NULL;
        }
    }

    // The connection attempt can take seconds; no lock is held meanwhile.
    CSocket socket;
    if (!socket.Connect(addr, NET_CONNECT_TIMEOUT_MS)) {
        LogDebug("net", "connection to %s failed: %s", addr.ToString().c_str(),
                 CSocket::LastError().c_str());
        return NULL;
    }
    socket.SetNoDelay();

    CNode* node = new CNode(socket, addr, false);
    CallConnectHandler(node);
    if (!RegisterNode(node)) {
        // Lost a race with a stop, another connection or the limit.
        LogDebug("net", "connection to %s dropped: cannot register the node",
                 addr.ToString().c_str());
        DestroyNode(node);
        return NULL;
    }
    LogPrintf("net: connected to %s as node %d", addr.ToString().c_str(), node->m_id);
    return node;
}

unsigned int NetNodeCount() {
    CScopedLock lock(g_nodesLock);
    return (unsigned int)g_nodes.size();
}

unsigned int NetOutboundCount() {
    CScopedLock lock(g_nodesLock);
    unsigned int count = 0;
    for (size_t i = 0; i < g_nodes.size(); i++) {
        if (!g_nodes[i]->m_inbound) {
            count++;
        }
    }
    return count;
}

bool NetIsConnected(const CService& addr) {
    CScopedLock lock(g_nodesLock);
    for (size_t i = 0; i < g_nodes.size(); i++) {
        if (g_nodes[i]->m_addr == addr) {
            return true;
        }
    }
    return false;
}

void NetRelayInventory(const CInv& inv, const CNode* except) {
    CScopedLock lock(g_nodesLock);
    for (size_t i = 0; i < g_nodes.size(); i++) {
        CNode* node = g_nodes[i];
        if (node == except || !node->IsReady()) {
            continue;
        }
        node->QueueInventory(inv);
    }
}

void NetDescribeNodes(std::vector<std::string>& lines) {
    lines.clear();
    CScopedLock lock(g_nodesLock);
    for (size_t i = 0; i < g_nodes.size(); i++) {
        lines.push_back(g_nodes[i]->ToString());
    }
}

uint16 NetListenPort() {
    return g_listenPort;
}
// split peer handshake validation on shutdown
// document key pool refill
