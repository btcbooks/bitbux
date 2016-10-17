#include "harness.h"

#include <string.h>
#include <string>
#include <vector>

#include "core_chain_params.h"
#include "core_serialize.h"
#include "util_signal.h"
#include "util_sync.h"
#include "util_time.h"
#include "net_framing.h"
#include "net_manager.h"
#include "net_message_header.h"
#include "net_node.h"
#include "net_test_util.h"
#include "net_timeouts.h"

namespace {

const size_t ECHO_PAYLOAD_SIZE = 8;

// What the handlers of the tests saw.
CCriticalSection g_seenLock;
std::vector<std::string> g_seenCommands;
std::vector<ByteVec> g_seenPayloads;
int g_seenConnects = 0;
int g_seenDisconnects = 0;
int g_seenTicks = 0;
bool g_lastConnectInbound = false;

void ResetSeen() {
    CScopedLock lock(g_seenLock);
    g_seenCommands.clear();
    g_seenPayloads.clear();
    g_seenConnects = 0;
    g_seenDisconnects = 0;
    g_seenTicks = 0;
    g_lastConnectInbound = false;
}

// Records the message; answers "ping" with a "pong" carrying the same
// payload and rejects "reject".
bool RecordingMessageHandler(CNode* node, const std::string& command, CDataStream& payload) {
    {
        CScopedLock lock(g_seenLock);
        g_seenCommands.push_back(command);
        g_seenPayloads.push_back(payload.ToVector());
    }
    if (command == "ping") {
        node->PushMessage("pong", payload);
    }
    return command != "reject";
}

void RecordingTickHandler(CNode* node) {
    (void)node;
    CScopedLock lock(g_seenLock);
    g_seenTicks++;
}

void RecordingConnectHandler(CNode* node) {
    CScopedLock lock(g_seenLock);
    g_seenConnects++;
    g_lastConnectInbound = node->m_inbound;
}

void RecordingDisconnectHandler(CNode* node) {
    (void)node;
    CScopedLock lock(g_seenLock);
    g_seenDisconnects++;
}

void InstallHandlers() {
    NetSetMessageHandler(RecordingMessageHandler);
    NetSetTickHandler(RecordingTickHandler);
    NetSetConnectHandler(RecordingConnectHandler);
    NetSetDisconnectHandler(RecordingDisconnectHandler);
}

void RemoveHandlers() {
    NetSetMessageHandler(NULL);
    NetSetTickHandler(NULL);
    NetSetConnectHandler(NULL);
    NetSetDisconnectHandler(NULL);
}

size_t SeenCommandCount() {
    CScopedLock lock(g_seenLock);
    return g_seenCommands.size();
}

int SeenConnects() {
    CScopedLock lock(g_seenLock);
    return g_seenConnects;
}

int SeenDisconnects() {
    CScopedLock lock(g_seenLock);
    return g_seenDisconnects;
}

int SeenTicks() {
    CScopedLock lock(g_seenLock);
    return g_seenTicks;
}

// Bounded polling: true as soon as the counter reaches the wanted value.
bool WaitForCommands(size_t wanted) {
    for (int waited = 0; waited < NET_TEST_IO_TIMEOUT_MS; waited += NET_TEST_POLL_STEP_MS) {
        if (SeenCommandCount() >= wanted) {
            return true;
        }
        SleepMillis(NET_TEST_POLL_STEP_MS);
    }
    return SeenCommandCount() >= wanted;
}

bool WaitForConnects(int wanted) {
    for (int waited = 0; waited < NET_TEST_IO_TIMEOUT_MS; waited += NET_TEST_POLL_STEP_MS) {
        if (SeenConnects() >= wanted) {
            return true;
        }
        SleepMillis(NET_TEST_POLL_STEP_MS);
    }
    return SeenConnects() >= wanted;
}

bool WaitForDisconnects(int wanted) {
    for (int waited = 0; waited < NET_TEST_IO_TIMEOUT_MS; waited += NET_TEST_POLL_STEP_MS) {
        if (SeenDisconnects() >= wanted) {
            return true;
        }
        SleepMillis(NET_TEST_POLL_STEP_MS);
    }
    return SeenDisconnects() >= wanted;
}

bool WaitForNodeCount(unsigned int wanted) {
    for (int waited = 0; waited < NET_TEST_IO_TIMEOUT_MS; waited += NET_TEST_POLL_STEP_MS) {
        if (NetNodeCount() == wanted) {
            return true;
        }
        SleepMillis(NET_TEST_POLL_STEP_MS);
    }
    return NetNodeCount() == wanted;
}

// Starts the service listening on the first free candidate port.
bool StartListening(CService& bound) {
    for (unsigned int i = 0; i < NetTestPortCandidates(); i++) {
        CService candidate = NetTestLoopback(NetTestPort(i));
        std::string error;
        if (NetStart(candidate, true, &error)) {
            bound = candidate;
            return true;
        }
    }
    return false;
}

ByteVec EchoPayload() {
    ByteVec payload(ECHO_PAYLOAD_SIZE);
    for (size_t i = 0; i < payload.size(); i++) {
        payload[i] = (unsigned char)(0xa0 + i);
    }
    return payload;
}

bool SendFrame(CSocket& socket, const char* command, const ByteVec& payload) {
    ByteVec frame;
    BuildFrame(Params(), command, payload.empty() ? NULL : &payload[0], payload.size(), frame);
    return socket.SendAll(&frame[0], frame.size(), NET_TEST_IO_TIMEOUT_MS);
}

// Reads one message with a payload of a known size from a raw socket.
bool ReadFrame(CSocket& socket, size_t payloadSize, std::string& command, ByteVec& payload) {
    ByteVec wire(MESSAGE_HEADER_SIZE + payloadSize);
    if (!socket.RecvAll(&wire[0], wire.size(), NET_TEST_IO_TIMEOUT_MS)) {
        return false;
    }
    CDataStream buffer(wire);
    CDataStream body;
    if (ExtractFrame(Params(), buffer, command, body) != FRAME_OK) {
        return false;
    }
    payload = body.ToVector();
    return buffer.Empty();
}

// The peer closed the connection: the socket turns readable with no data.
bool SeesClose(CSocket& socket) {
    if (socket.WaitReadable(NET_TEST_IO_TIMEOUT_MS) != 1) {
        return false;
    }
    unsigned char byte = 0;
    return socket.Recv(&byte, 1) <= 0;
}

}

BB_TEST(net_manager_node_defaults) {
    CService addr = NetTestLoopback(7001);
    CNode first(CSocket(), addr, false);
    CNode second(CSocket(), addr, true);

    BB_CHECK(second.m_id > first.m_id);
    BB_CHECK(first.m_addr == addr);
    BB_CHECK(!first.m_inbound);
    BB_CHECK(second.m_inbound);
    BB_CHECK(!first.m_socket.IsValid());

    BB_CHECK(first.m_version == 0);
    BB_CHECK(first.m_services == 0);
    BB_CHECK(first.m_pingNonce == 0);
    BB_CHECK(first.m_misbehavior == 0);
    BB_CHECK(first.m_startHeight == 0);
    BB_CHECK(first.m_agent.empty());
    BB_CHECK(!first.m_disconnect);
    BB_CHECK(!first.m_sentVersion && !first.m_gotVersion && !first.m_gotVerack);
    BB_CHECK(!first.m_requestedAddresses);
    BB_CHECK(first.m_hashContinue.IsNull());
    BB_CHECK(first.m_send.empty());
    BB_CHECK(first.m_recv.Empty());
    BB_CHECK(first.m_lastRecv == first.m_timeConnected);
    BB_CHECK(first.m_lastSend == first.m_timeConnected);
    BB_CHECK(first.ToString().find(addr.ToString()) != std::string::npos);
}

BB_TEST(net_manager_node_ready_state) {
    CNode node(CSocket(), NetTestLoopback(7001), false);
    BB_CHECK(!node.IsReady());
    node.m_sentVersion = true;
    BB_CHECK(!node.IsReady());
    node.m_gotVersion = true;
    BB_CHECK(!node.IsReady());
    node.m_gotVerack = true;
    BB_CHECK(node.IsReady());

    node.m_sentVersion = false;
    BB_CHECK(!node.IsReady());
    node.m_sentVersion = true;
    BB_CHECK(node.IsReady());

    node.Disconnect();
    BB_CHECK(node.m_disconnect);
    BB_CHECK(!node.IsReady());
}

BB_TEST(net_manager_node_push_message_frames) {
    CNode node(CSocket(), NetTestLoopback(7001), false);
    ByteVec body = EchoPayload();
    CDataStream payload(body);

    node.PushMessage("ping", payload);
    node.PushMessage("welcome");
    BB_CHECK(node.m_send.size() == 2 * MESSAGE_HEADER_SIZE + body.size());
    // The caller's stream is not consumed.
    BB_CHECK(payload.Size() == body.size());

    CDataStream wire(node.m_send);
    std::string command;
    CDataStream got;
    BB_CHECK(ExtractFrame(Params(), wire, command, got) == FRAME_OK);
    BB_CHECK_EQUAL_STR(command, "ping");
    BB_CHECK(got.ToVector() == body);
    BB_CHECK(ExtractFrame(Params(), wire, command, got) == FRAME_OK);
    BB_CHECK_EQUAL_STR(command, "welcome");
    BB_CHECK(got.Empty());
    BB_CHECK(wire.Empty());
    BB_CHECK(!node.m_disconnect);
}

BB_TEST(net_manager_node_send_buffer_bound) {
    CNode node(CSocket(), NetTestLoopback(7001), false);
    // Leave room for less than one more empty message.
    node.m_send.resize(MAX_SEND_BUFFER - MESSAGE_HEADER_SIZE + 1);
    node.PushMessage("welcome");
    BB_CHECK(node.m_disconnect);
    BB_CHECK(node.m_send.size() == MAX_SEND_BUFFER - MESSAGE_HEADER_SIZE + 1);

    CNode exact(CSocket(), NetTestLoopback(7001), false);
    exact.m_send.resize(MAX_SEND_BUFFER - MESSAGE_HEADER_SIZE);
    exact.PushMessage("welcome");
    BB_CHECK(!exact.m_disconnect);
    BB_CHECK(exact.m_send.size() == MAX_SEND_BUFFER);
}

BB_TEST(net_manager_node_misbehavior) {
    CNode node(CSocket(), NetTestLoopback(7001), true);
    BB_CHECK(!node.Misbehaving(0, "nothing"));
    BB_CHECK(!node.Misbehaving(-5, "negative"));
    BB_CHECK(node.m_misbehavior == 0);

    BB_CHECK(!node.Misbehaving(MISBEHAVIOR_LIMIT - 1, "almost"));
    BB_CHECK(node.m_misbehavior == MISBEHAVIOR_LIMIT - 1);
    BB_CHECK(!node.m_disconnect);

    BB_CHECK(node.Misbehaving(1, "last straw"));
    BB_CHECK(node.m_misbehavior == MISBEHAVIOR_LIMIT);
    BB_CHECK(node.m_disconnect);

    CNode other(CSocket(), NetTestLoopback(7001), true);
    BB_CHECK(other.Misbehaving(MISBEHAVIOR_LIMIT + 50, NULL));
    BB_CHECK(other.m_disconnect);
}

BB_TEST(net_manager_node_inventory) {
    CNode node(CSocket(), NetTestLoopback(7001), false);
    CInv a(INV_TX, uint256(1));
    CInv b(INV_BLOCK, uint256(1));
    CInv c(INV_TX, uint256(2));

    node.AddKnownInventory(a);
    node.QueueInventory(a);
    node.QueueInventory(b);
    node.QueueInventory(c);

    std::vector<CInv> out;
    out.push_back(a);
    node.TakeInventory(out);
    // The known object is not announced back; the rest keeps its order.
    BB_CHECK(out.size() == 2);
    if (out.size() == 2) {
        BB_CHECK(out[0] == b);
        BB_CHECK(out[1] == c);
    }

    // Taking empties the queue.
    node.TakeInventory(out);
    BB_CHECK(out.empty());
    BB_CHECK(node.m_knownInv.size() == 1);
}

BB_TEST(net_manager_node_known_inventory_bound) {
    CNode node(CSocket(), NetTestLoopback(7001), false);
    for (size_t i = 0; i < MAX_KNOWN_INVENTORY; i++) {
        node.AddKnownInventory(CInv(INV_TX, uint256((uint64)i)));
    }
    BB_CHECK(node.m_knownInv.size() == MAX_KNOWN_INVENTORY);

    // The entry that hits the bound starts a fresh set.
    CInv extra(INV_BLOCK, uint256(7));
    node.AddKnownInventory(extra);
    BB_CHECK(node.m_knownInv.size() == 1);
    BB_CHECK(node.m_knownInv.count(extra) == 1);
}

BB_TEST(net_manager_timeout_predicates) {
    CNode node(CSocket(), NetTestLoopback(7001), true);
    int64 start = node.m_timeConnected;

    BB_CHECK(!NodeHandshakeTimedOut(node, start));
    BB_CHECK(!NodeHandshakeTimedOut(node, start + NET_HANDSHAKE_TIMEOUT_SEC));
    BB_CHECK(NodeHandshakeTimedOut(node, start + NET_HANDSHAKE_TIMEOUT_SEC + 1));
    node.m_gotVersion = true;
    BB_CHECK(!NodeHandshakeTimedOut(node, start + NET_HANDSHAKE_TIMEOUT_SEC + 1));

    BB_CHECK(!NodeIdleTimedOut(node, start));
    BB_CHECK(!NodeIdleTimedOut(node, start + NET_IDLE_TIMEOUT_SEC));
    BB_CHECK(NodeIdleTimedOut(node, start + NET_IDLE_TIMEOUT_SEC + 1));
    node.m_lastRecv = start + 10;
    BB_CHECK(!NodeIdleTimedOut(node, start + NET_IDLE_TIMEOUT_SEC + 10));
    BB_CHECK(NodeIdleTimedOut(node, start + NET_IDLE_TIMEOUT_SEC + 11));

    BB_CHECK(!NodeLingerExpired(0, 1000000));
    BB_CHECK(!NodeLingerExpired(5000, 5000));
    BB_CHECK(!NodeLingerExpired(5000, 5000 + NET_DISCONNECT_LINGER_MS));
    BB_CHECK(NodeLingerExpired(5000, 5000 + NET_DISCONNECT_LINGER_MS + 1));
    BB_CHECK(NodeLingerExpired(5000, 4000));
}

BB_TEST(net_manager_idle_when_stopped) {
    NetStop();
    BB_CHECK(!NetRunning());
    BB_CHECK(NetNodeCount() == 0);
    BB_CHECK(NetOutboundCount() == 0);
    BB_CHECK(NetListenPort() == 0);
    BB_CHECK(!NetIsConnected(NetTestLoopback(7001)));
    BB_CHECK(NetConnect(NetTestLoopback(7001)) == NULL);

    std::vector<std::string> lines;
    lines.push_back("stale");
    NetDescribeNodes(lines);
    BB_CHECK(lines.empty());

    // Relaying with nobody connected is a no-op.
    NetRelayInventory(CInv(INV_TX, uint256(1)), NULL);
}

BB_TEST(net_manager_start_stop_without_listening) {
    ResetShutdown();
    RemoveHandlers();
    std::string error;
    BB_CHECK(NetStart(CService(), false, &error));
    BB_CHECK(NetRunning());
    BB_CHECK(NetListenPort() == 0);

    // A second start is refused and explains why.
    BB_CHECK(!NetStart(CService(), false, &error));
    BB_CHECK(!error.empty());
    BB_CHECK(NetRunning());

    NetStop();
    BB_CHECK(!NetRunning());

    // The service can be started again after a stop.
    BB_CHECK(NetStart(CService(), false, NULL));
    BB_CHECK(NetRunning());
    NetStop();
    BB_CHECK(!NetRunning());
}

BB_TEST(net_manager_listen_port_conflict) {
    ResetShutdown();
    RemoveHandlers();
    CSocket blocker;
    CService bound;
    BB_CHECK(NetTestListen(blocker, bound));
    if (!blocker.IsValid()) {
        return;
    }
    std::string error;
    BB_CHECK(!NetStart(bound, true, &error));
    BB_CHECK(!error.empty());
    BB_CHECK(!NetRunning());
    BB_CHECK(NetListenPort() == 0);
    blocker.Close();
}

BB_TEST(net_manager_inbound_message_roundtrip) {
    ResetShutdown();
    ResetSeen();
    InstallHandlers();

    CService bound;
    BB_CHECK(StartListening(bound));
    if (!NetRunning()) {
        RemoveHandlers();
        return;
    }
    BB_CHECK(NetListenPort() == bound.m_port);

    CSocket client;
    BB_CHECK(client.Connect(bound, NET_TEST_IO_TIMEOUT_MS));
    BB_CHECK(WaitForConnects(1));
    BB_CHECK(WaitForNodeCount(1));
    BB_CHECK(NetOutboundCount() == 0);
    {
        CScopedLock lock(g_seenLock);
        BB_CHECK(g_lastConnectInbound);
    }

    // One message in, recorded by the handler.
    ByteVec body = EchoPayload();
    BB_CHECK(SendFrame(client, "ping", body));
    BB_CHECK(WaitForCommands(1));
    {
        CScopedLock lock(g_seenLock);
        BB_CHECK(g_seenCommands.size() == 1);
        if (g_seenCommands.size() == 1) {
            BB_CHECK_EQUAL_STR(g_seenCommands[0], "ping");
            BB_CHECK(g_seenPayloads[0] == body);
        }
    }

    // The answer queued by the handler travels back.
    std::string command;
    ByteVec answer;
    BB_CHECK(ReadFrame(client, body.size(), command, answer));
    BB_CHECK_EQUAL_STR(command, "pong");
    BB_CHECK(answer == body);

    // Two messages written at once are both delivered, in order.
    ByteVec frames;
    BuildFrame(Params(), "have", &body[0], body.size(), frames);
    BuildFrame(Params(), "welcome", NULL, 0, frames);
    BB_CHECK(client.SendAll(&frames[0], frames.size(), NET_TEST_IO_TIMEOUT_MS));
    BB_CHECK(WaitForCommands(3));
    {
        CScopedLock lock(g_seenLock);
        BB_CHECK(g_seenCommands.size() == 3);
        if (g_seenCommands.size() == 3) {
            BB_CHECK_EQUAL_STR(g_seenCommands[1], "have");
            BB_CHECK_EQUAL_STR(g_seenCommands[2], "welcome");
            BB_CHECK(g_seenPayloads[2].empty());
        }
    }
    BB_CHECK(SeenTicks() > 0);

    std::vector<std::string> lines;
    NetDescribeNodes(lines);
    BB_CHECK(lines.size() == 1);

    BB_CHECK(SeenDisconnects() == 0);
    NetStop();
    BB_CHECK(!NetRunning());
    BB_CHECK(NetNodeCount() == 0);
    BB_CHECK(NetListenPort() == 0);
    BB_CHECK(SeenConnects() == 1);
    BB_CHECK(SeenDisconnects() == 1);
    BB_CHECK(SeesClose(client));

    client.Close();
    RemoveHandlers();
}

BB_TEST(net_manager_bad_header_disconnects) {
    ResetShutdown();
    ResetSeen();
    InstallHandlers();

    CService bound;
    BB_CHECK(StartListening(bound));
    if (!NetRunning()) {
        RemoveHandlers();
        return;
    }

    CSocket client;
    BB_CHECK(client.Connect(bound, NET_TEST_IO_TIMEOUT_MS));
    BB_CHECK(WaitForConnects(1));

    // A full header of bytes that cannot be the network magic.
    ByteVec garbage(MESSAGE_HEADER_SIZE);
    for (size_t i = 0; i < garbage.size(); i++) {
        garbage[i] = (unsigned char)(Params().m_magic[0] ^ 0xff);
    }
    BB_CHECK(client.SendAll(&garbage[0], garbage.size(), NET_TEST_IO_TIMEOUT_MS));

    BB_CHECK(WaitForDisconnects(1));
    BB_CHECK(WaitForNodeCount(0));
    BB_CHECK(SeenCommandCount() == 0);
    BB_CHECK(SeesClose(client));
    client.Close();

    NetStop();
    BB_CHECK(SeenDisconnects() == 1);
    RemoveHandlers();
}

BB_TEST(net_manager_peer_close_removes_node) {
    ResetShutdown();
    ResetSeen();
    InstallHandlers();

    CService bound;
    BB_CHECK(StartListening(bound));
    if (!NetRunning()) {
        RemoveHandlers();
        return;
    }

    CSocket client;
    BB_CHECK(client.Connect(bound, NET_TEST_IO_TIMEOUT_MS));
    BB_CHECK(WaitForConnects(1));
    BB_CHECK(WaitForNodeCount(1));

    client.Close();
    BB_CHECK(WaitForDisconnects(1));
    BB_CHECK(WaitForNodeCount(0));

    NetStop();
    BB_CHECK(SeenConnects() == 1);
    BB_CHECK(SeenDisconnects() == 1);
    RemoveHandlers();
}

BB_TEST(net_manager_bad_checksum_and_rejection_keep_node) {
    ResetShutdown();
    ResetSeen();
    InstallHandlers();

    CService bound;
    BB_CHECK(StartListening(bound));
    if (!NetRunning()) {
        RemoveHandlers();
        return;
    }

    CSocket client;
    BB_CHECK(client.Connect(bound, NET_TEST_IO_TIMEOUT_MS));
    BB_CHECK(WaitForConnects(1));

    // A damaged message is dropped, a rejected one only costs score; the
    // message after them still arrives.
    ByteVec body = EchoPayload();
    ByteVec wire;
    BuildFrame(Params(), "tx", &body[0], body.size(), wire);
    wire[wire.size() - 1] ^= 0x01;
    BuildFrame(Params(), "reject", &body[0], body.size(), wire);
    BuildFrame(Params(), "have", &body[0], body.size(), wire);
    BB_CHECK(client.SendAll(&wire[0], wire.size(), NET_TEST_IO_TIMEOUT_MS));

    BB_CHECK(WaitForCommands(2));
    {
        CScopedLock lock(g_seenLock);
        BB_CHECK(g_seenCommands.size() == 2);
        if (g_seenCommands.size() == 2) {
            BB_CHECK_EQUAL_STR(g_seenCommands[0], "reject");
            BB_CHECK_EQUAL_STR(g_seenCommands[1], "have");
        }
    }
    BB_CHECK(NetNodeCount() == 1);
    BB_CHECK(SeenDisconnects() == 0);
    {
        CScopedLock lock(g_nodesLock);
        BB_CHECK(g_nodes.size() == 1);
        if (g_nodes.size() == 1) {
            // One checksum failure and one rejection, ten points each.
            BB_CHECK(g_nodes[0]->m_misbehavior == 20);
        }
    }

    NetStop();
    client.Close();
    RemoveHandlers();
}

BB_TEST(net_manager_outbound_connect) {
    ResetShutdown();
    ResetSeen();
    InstallHandlers();

    // A plain listening socket plays the remote peer.
    CSocket remote;
    CService remoteAddr;
    BB_CHECK(NetTestListen(remote, remoteAddr));
    if (!remote.IsValid()) {
        RemoveHandlers();
        return;
    }

    BB_CHECK(NetStart(CService(), false, NULL));
    CNode* node = NetConnect(remoteAddr);
    BB_CHECK(node != NULL);
    if (node == NULL) {
        NetStop();
        remote.Close();
        RemoveHandlers();
        return;
    }
    BB_CHECK(!node->m_inbound);
    BB_CHECK(node->m_addr == remoteAddr);
    BB_CHECK(NetNodeCount() == 1);
    BB_CHECK(NetOutboundCount() == 1);
    BB_CHECK(NetIsConnected(remoteAddr));
    BB_CHECK(SeenConnects() == 1);
    {
        CScopedLock lock(g_seenLock);
        BB_CHECK(!g_lastConnectInbound);
    }

    // The same peer is not connected twice.
    BB_CHECK(NetConnect(remoteAddr) == NULL);
    BB_CHECK(NetNodeCount() == 1);
    BB_CHECK(SeenConnects() == 1);

    CSocket accepted;
    CService seen;
    BB_CHECK(remote.WaitReadable(NET_TEST_IO_TIMEOUT_MS) == 1);
    BB_CHECK(remote.Accept(accepted, seen));

    // What the node queues reaches the remote side.
    ByteVec body = EchoPayload();
    CDataStream payload(body);
    {
        CScopedLock lock(g_nodesLock);
        node->PushMessage("hello", payload);
    }
    std::string command;
    ByteVec got;
    BB_CHECK(ReadFrame(accepted, body.size(), command, got));
    BB_CHECK_EQUAL_STR(command, "hello");
    BB_CHECK(got == body);

    // Relaying skips nodes that have not finished the handshake.
    CInv inv(INV_BLOCK, uint256(5));
    NetRelayInventory(inv, NULL);
    std::vector<CInv> queued;
    {
        CScopedLock lock(g_nodesLock);
        node->TakeInventory(queued);
    }
    BB_CHECK(queued.empty());

    NetStop();
    BB_CHECK(SeenDisconnects() == 1);
    BB_CHECK(NetNodeCount() == 0);
    BB_CHECK(!NetIsConnected(remoteAddr));
    BB_CHECK(SeesClose(accepted));

    accepted.Close();
    remote.Close();
    RemoveHandlers();
}
// document Berkeley DB cursor scope under load
// tidy checkqueue batching under load
// rename coin selection loop for older peers
