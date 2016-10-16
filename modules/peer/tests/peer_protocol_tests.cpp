#include "harness.h"

#include <string>
#include <vector>

#include "core_block_locator.h"
#include "core_chain_params.h"
#include "core_limits.h"
#include "core_serialize.h"
#include "core_uint256.h"
#include "util_path.h"
#include "util_time.h"
#include "block_block.h"
#include "block_store.h"
#include "db_env.h"
#include "chain_state.h"
#include "net_address.h"
#include "net_framing.h"
#include "net_inv.h"
#include "net_manager.h"
#include "net_node.h"
#include "net_socket.h"
#include "tx_transaction.h"
#include "peer_addr_man.h"
#include "peer_handshake.h"
#include "peer_manager.h"
#include "peer_protocol.h"
#include "peer_version.h"

namespace {

const int64 TEST_NOW = 1700000000LL;
const uint16 TEST_PORT = 7813;
const uint64 REMOTE_NONCE = 0x0123456789abcdefULL;
const int REMOTE_HEIGHT = 0;

CService MakeService(unsigned char a, unsigned char b, unsigned char c, unsigned char d) {
    unsigned char ip[NET_IPV4_SIZE];
    ip[0] = a;
    ip[1] = b;
    ip[2] = c;
    ip[3] = d;
    return CService(ip, TEST_PORT);
}

// Payload of a "hello" as a remote peer would send it.
CDataStream RemoteHello(int32 version, const std::string& agent) {
    CVersionMessage hello;
    hello.m_version = version;
    hello.m_services = NODE_LEDGER;
    hello.m_time = GetTime();
    hello.m_addrRecv = MakeService(8, 1, 2, 3);
    hello.m_nonce = REMOTE_NONCE;
    hello.m_agent = agent;
    hello.m_startHeight = REMOTE_HEIGHT;
    CDataStream payload;
    payload << hello;
    return payload;
}

// Everything the node queued for sending, as a stream of frames.
CDataStream Outgoing(CNode& node) {
    CDataStream s;
    if (!node.m_send.empty()) {
        s.Write(&node.m_send[0], node.m_send.size());
    }
    return s;
}

// Takes the next frame; false when there is no complete frame left.
bool NextFrame(CDataStream& frames, std::string& command, CDataStream& payload) {
    command.clear();
    payload.Clear();
    return ExtractFrame(Params(), frames, command, payload) == FRAME_OK;
}

bool Deliver(CNode& node, const char* command, CDataStream& payload) {
    return PeerProcessMessage(&node, command, payload);
}

bool DeliverEmpty(CNode& node, const char* command) {
    CDataStream payload;
    return PeerProcessMessage(&node, command, payload);
}

// Runs the handshake as the remote side would and discards what the node
// sent meanwhile.
void CompleteHandshake(CNode& node) {
    if (!node.m_inbound) {
        PeerNodeConnected(&node);
    }
    CDataStream hello = RemoteHello(PROTOCOL_VERSION, "/remote:1.0/");
    Deliver(node, PEER_CMD_HELLO, hello);
    DeliverEmpty(node, PEER_CMD_WELCOME);
    node.m_send.clear();
}

CDataStream InventoryPayload(const std::vector<CInv>& inventory) {
    CDataStream payload;
    WriteCompactSize(payload, (uint64)inventory.size());
    for (size_t i = 0; i < inventory.size(); i++) {
        payload << inventory[i];
    }
    return payload;
}

// Reads back an inventory list from a frame payload.
bool ParseInventory(CDataStream& payload, std::vector<CInv>& out) {
    out.clear();
    uint64 count = ReadCompactSize(payload);
    if (!payload.Good() || count > MAX_INV_ENTRIES) {
        return false;
    }
    for (uint64 i = 0; i < count; i++) {
        CInv inv;
        payload >> inv;
        if (!payload.Good()) {
            return false;
        }
        out.push_back(inv);
    }
    return payload.Empty();
}

void Cleanup(CNode& node) {
    PeerNodeDisconnected(&node);
    PeerResetProtocolState();
    ResetTimeSamples();
}

}

BB_TEST(peer_protocol_command_table) {
    BB_CHECK(PeerCommandCount() == 12);

    const CPeerCommand* hello = FindPeerCommand(PEER_CMD_HELLO);
    BB_CHECK(hello != NULL);
    BB_CHECK(hello != NULL && !hello->m_needsHandshake);
    const CPeerCommand* welcome = FindPeerCommand("welcome");
    BB_CHECK(welcome != NULL && !welcome->m_needsHandshake);

    const char* const afterHandshake[] = {
        PEER_CMD_PING, PEER_CMD_PONG, PEER_CMD_GETPEERS, PEER_CMD_PEERS, PEER_CMD_HAVE,
        PEER_CMD_WANT, PEER_CMD_GETCHAIN, PEER_CMD_BLOCK, PEER_CMD_TX, PEER_CMD_GETPOOL
    };
    for (size_t i = 0; i < sizeof(afterHandshake) / sizeof(afterHandshake[0]); i++) {
        const CPeerCommand* entry = FindPeerCommand(afterHandshake[i]);
        BB_CHECK(entry != NULL);
        BB_CHECK(entry != NULL && entry->m_needsHandshake);
        BB_CHECK(entry != NULL && entry->m_handler != NULL);
    }

    BB_CHECK(FindPeerCommand("") == NULL);
    BB_CHECK(FindPeerCommand("HELLO") == NULL);
    BB_CHECK(FindPeerCommand("hello ") == NULL);
    BB_CHECK(FindPeerCommand("nonsense") == NULL);
}

BB_TEST(peer_protocol_messages_before_hello_rejected) {
    SelectParams(NETWORK_MAIN);
    CNode node(CSocket(), CService(), true);
    BB_CHECK(node.m_misbehavior == 0);

    // The message is well formed, so the handler result is true; the
    // offence is recorded on the node.
    CDataStream ping;
    ping << (uint64)7;
    BB_CHECK(Deliver(node, PEER_CMD_PING, ping));
    BB_CHECK(node.m_misbehavior == PEER_SCORE_BEFORE_HELLO);
    BB_CHECK(node.m_send.empty());
    BB_CHECK(!node.m_gotVersion);

    BB_CHECK(DeliverEmpty(node, PEER_CMD_WELCOME));
    BB_CHECK(node.m_misbehavior == 2 * PEER_SCORE_BEFORE_HELLO);
    BB_CHECK(!node.m_gotVerack);
    BB_CHECK(!node.IsReady());

    BB_CHECK(DeliverEmpty(node, "nonsense"));
    BB_CHECK(node.m_misbehavior == 3 * PEER_SCORE_BEFORE_HELLO);
    BB_CHECK(node.m_send.empty());
    Cleanup(node);
}

BB_TEST(peer_protocol_hello_old_version_disconnects) {
    SelectParams(NETWORK_MAIN);
    CNode node(CSocket(), CService(), true);
    BB_CHECK(!node.m_disconnect);

    CDataStream hello = RemoteHello(MIN_PEER_PROTOCOL_VERSION - 1, "/old:0.0/");
    BB_CHECK(Deliver(node, PEER_CMD_HELLO, hello));
    BB_CHECK(node.m_disconnect);
    BB_CHECK(!node.m_gotVersion);
    BB_CHECK(node.m_send.empty());
    Cleanup(node);
}

BB_TEST(peer_protocol_hello_malformed) {
    SelectParams(NETWORK_MAIN);
    CNode node(CSocket(), CService(), true);

    // Cut off in the middle.
    CDataStream full = RemoteHello(PROTOCOL_VERSION, "/remote:1.0/");
    ByteVec bytes = full.ToVector();
    CDataStream cut;
    cut.Write(&bytes[0], bytes.size() - 1);
    BB_CHECK(!Deliver(node, PEER_CMD_HELLO, cut));
    BB_CHECK(!node.m_gotVersion);

    // Agent longer than allowed.
    CDataStream longAgent = RemoteHello(PROTOCOL_VERSION, std::string(MAX_AGENT_LENGTH + 1, 'a'));
    BB_CHECK(!Deliver(node, PEER_CMD_HELLO, longAgent));
    BB_CHECK(!node.m_gotVersion);

    CDataStream empty;
    BB_CHECK(!Deliver(node, PEER_CMD_HELLO, empty));
    BB_CHECK(node.m_send.empty());
    Cleanup(node);
}

BB_TEST(peer_protocol_inbound_handshake) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    CNode node(CSocket(), CService(), true);

    // Nothing is sent to a peer that connected until it says hello.
    PeerNodeConnected(&node);
    BB_CHECK(node.m_send.empty());

    std::string dirtyAgent = "/remote";
    dirtyAgent += '\n';
    dirtyAgent += "1.0/";
    CDataStream hello = RemoteHello(PROTOCOL_VERSION, dirtyAgent);
    BB_CHECK(Deliver(node, PEER_CMD_HELLO, hello));
    BB_CHECK(!node.m_disconnect);
    BB_CHECK(node.m_gotVersion);
    BB_CHECK(node.m_sentVersion);
    BB_CHECK(node.m_version == PROTOCOL_VERSION);
    BB_CHECK(node.m_services == NODE_LEDGER);
    BB_CHECK(node.m_startHeight == REMOTE_HEIGHT);
    BB_CHECK_EQUAL_STR(node.m_agent, "/remote?1.0/");
    BB_CHECK(!node.IsReady());

    // The answer is our hello followed by welcome, and nothing else.
    CDataStream frames = Outgoing(node);
    std::string command;
    CDataStream payload;
    BB_CHECK(NextFrame(frames, command, payload));
    BB_CHECK_EQUAL_STR(command, "hello");
    CVersionMessage ours;
    BB_CHECK(ParseVersionMessage(payload, ours));
    BB_CHECK(ours.m_version == PROTOCOL_VERSION);
    BB_CHECK(ours.m_time == TEST_NOW);
    BB_CHECK_EQUAL_STR(ours.m_agent, USER_AGENT);
    BB_CHECK(ours.m_nonce != 0);
    BB_CHECK(IsLocalNonce(ours.m_nonce));
    BB_CHECK(!IsLocalNonce(REMOTE_NONCE));
    BB_CHECK(ours.m_addrRecv == node.m_addr);

    BB_CHECK(NextFrame(frames, command, payload));
    BB_CHECK_EQUAL_STR(command, "welcome");
    BB_CHECK(payload.Empty());
    BB_CHECK(!NextFrame(frames, command, payload));
    BB_CHECK(frames.Empty());

    // The welcome of the peer completes the handshake.
    node.m_send.clear();
    BB_CHECK(DeliverEmpty(node, PEER_CMD_WELCOME));
    BB_CHECK(node.m_gotVerack);
    BB_CHECK(node.IsReady());
    BB_CHECK(node.m_misbehavior == 0);

    // A second hello ends the connection.
    CDataStream again = RemoteHello(PROTOCOL_VERSION, "/remote:1.0/");
    BB_CHECK(Deliver(node, PEER_CMD_HELLO, again));
    BB_CHECK(node.m_disconnect);

    Cleanup(node);
    SetMockTime(0);
}

BB_TEST(peer_protocol_outbound_handshake) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    CNode node(CSocket(), MakeService(8, 1, 2, 3), false);

    // The dialing side speaks first.
    PeerNodeConnected(&node);
    BB_CHECK(node.m_sentVersion);
    CDataStream frames = Outgoing(node);
    std::string command;
    CDataStream payload;
    BB_CHECK(NextFrame(frames, command, payload));
    BB_CHECK_EQUAL_STR(command, "hello");
    BB_CHECK(!NextFrame(frames, command, payload));
    node.m_send.clear();

    // It answers the hello of the peer with welcome only.
    CDataStream hello = RemoteHello(PROTOCOL_VERSION, "/remote:1.0/");
    BB_CHECK(Deliver(node, PEER_CMD_HELLO, hello));
    frames = Outgoing(node);
    BB_CHECK(NextFrame(frames, command, payload));
    BB_CHECK_EQUAL_STR(command, "welcome");
    BB_CHECK(!NextFrame(frames, command, payload));
    node.m_send.clear();

    // Once ready it asks for addresses, exactly once. The ledger is not
    // open in this test, so no chain request follows.
    BB_CHECK(DeliverEmpty(node, PEER_CMD_WELCOME));
    BB_CHECK(node.IsReady());
    BB_CHECK(node.m_requestedAddresses);
    frames = Outgoing(node);
    BB_CHECK(NextFrame(frames, command, payload));
    BB_CHECK_EQUAL_STR(command, "getpeers");
    BB_CHECK(payload.Empty());
    BB_CHECK(!NextFrame(frames, command, payload));
    node.m_send.clear();

    BB_CHECK(DeliverEmpty(node, PEER_CMD_WELCOME));
    BB_CHECK(node.m_send.empty());

    Cleanup(node);
    SetMockTime(0);
}

BB_TEST(peer_protocol_self_connection_detected) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);

    // Our own hello, as sent on an outgoing connection,
    CNode dialing(CSocket(), MakeService(8, 1, 2, 3), false);
    PeerNodeConnected(&dialing);
    CDataStream frames = Outgoing(dialing);
    std::string command;
    CDataStream ownHello;
    BB_CHECK(NextFrame(frames, command, ownHello));
    BB_CHECK_EQUAL_STR(command, "hello");

    // arrives on an incoming one.
    CNode accepting(CSocket(), CService(), true);
    BB_CHECK(Deliver(accepting, PEER_CMD_HELLO, ownHello));
    BB_CHECK(accepting.m_disconnect);
    BB_CHECK(!accepting.m_gotVersion);
    BB_CHECK(accepting.m_send.empty());

    PeerNodeDisconnected(&dialing);
    Cleanup(accepting);
    SetMockTime(0);
}

BB_TEST(peer_protocol_ping_pong) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    CNode node(CSocket(), CService(), true);
    CompleteHandshake(node);
    BB_CHECK(node.IsReady());

    // A ping is echoed.
    CDataStream ping;
    ping << (uint64)0xfeedfacecafebeefULL;
    BB_CHECK(Deliver(node, PEER_CMD_PING, ping));
    CDataStream frames = Outgoing(node);
    std::string command;
    CDataStream payload;
    BB_CHECK(NextFrame(frames, command, payload));
    BB_CHECK_EQUAL_STR(command, "pong");
    uint64 echoed = 0;
    payload >> echoed;
    BB_CHECK(payload.Good());
    BB_CHECK(echoed == 0xfeedfacecafebeefULL);
    node.m_send.clear();

    // Truncated nonces are malformed.
    CDataStream shortPing;
    shortPing << (uint32)1;
    BB_CHECK(!Deliver(node, PEER_CMD_PING, shortPing));
    CDataStream shortPong;
    BB_CHECK(!Deliver(node, PEER_CMD_PONG, shortPong));

    // Our own ping goes out with the first tick and is cleared by the
    // matching pong only.
    node.m_lastPingSent = 0;
    node.m_pingNonce = 0;
    PeerTick(&node);
    BB_CHECK(node.m_pingNonce != 0);
    BB_CHECK(node.m_lastPingSent == TEST_NOW);
    frames = Outgoing(node);
    BB_CHECK(NextFrame(frames, command, payload));
    BB_CHECK_EQUAL_STR(command, "ping");
    uint64 sent = 0;
    payload >> sent;
    BB_CHECK(sent == node.m_pingNonce);
    node.m_send.clear();

    CDataStream wrongPong;
    wrongPong << (uint64)(sent + 1);
    BB_CHECK(Deliver(node, PEER_CMD_PONG, wrongPong));
    BB_CHECK(node.m_pingNonce == sent);
    CDataStream rightPong;
    rightPong << sent;
    BB_CHECK(Deliver(node, PEER_CMD_PONG, rightPong));
    BB_CHECK(node.m_pingNonce == 0);

    // No new ping before the interval has passed.
    SetMockTime(TEST_NOW + NET_PING_INTERVAL_SEC - 1);
    PeerTick(&node);
    BB_CHECK(node.m_send.empty());
    SetMockTime(TEST_NOW + NET_PING_INTERVAL_SEC);
    PeerTick(&node);
    BB_CHECK(node.m_pingNonce != 0);
    BB_CHECK(!node.m_send.empty());

    Cleanup(node);
    SetMockTime(0);
}

BB_TEST(peer_protocol_ping_timeout) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    CNode node(CSocket(), CService(), true);
    CompleteHandshake(node);

    node.m_lastPingSent = 0;
    node.m_pingNonce = 0;
    PeerTick(&node);
    BB_CHECK(node.m_pingNonce != 0);
    uint64 outstanding = node.m_pingNonce;

    // Exactly three intervals without an answer are still tolerated, and
    // no second ping is stacked on the first.
    int64 limit = (int64)NET_PING_INTERVAL_SEC * PEER_PING_TIMEOUT_INTERVALS;
    SetMockTime(TEST_NOW + limit);
    PeerTick(&node);
    BB_CHECK(!node.m_disconnect);
    BB_CHECK(node.m_pingNonce == outstanding);

    SetMockTime(TEST_NOW + limit + 1);
    PeerTick(&node);
    BB_CHECK(node.m_disconnect);

    Cleanup(node);
    SetMockTime(0);
}

BB_TEST(peer_protocol_tick_flushes_inventory_in_batches) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    CNode node(CSocket(), CService(), true);

    // Before the handshake a tick sends nothing.
    PeerTick(&node);
    BB_CHECK(node.m_send.empty());

    CompleteHandshake(node);
    // Keep the ping out of the picture: one was "just sent and answered".
    node.m_lastPingSent = TEST_NOW;
    node.m_pingNonce = 0;

    const unsigned int total = 2 * PEER_INV_FLUSH_BATCH + 500;
    for (unsigned int i = 0; i < total; i++) {
        node.QueueInventory(CInv(INV_TX, uint256((uint64)(i + 1))));
    }
    PeerTick(&node);

    CDataStream frames = Outgoing(node);
    std::string command;
    CDataStream payload;
    std::vector<CInv> batch;
    size_t received = 0;
    const size_t expected[] = { PEER_INV_FLUSH_BATCH, PEER_INV_FLUSH_BATCH, 500 };
    for (size_t i = 0; i < sizeof(expected) / sizeof(expected[0]); i++) {
        BB_CHECK(NextFrame(frames, command, payload));
        BB_CHECK_EQUAL_STR(command, "have");
        BB_CHECK(ParseInventory(payload, batch));
        BB_CHECK(batch.size() == expected[i]);
        received += batch.size();
    }
    BB_CHECK(received == total);
    BB_CHECK(!NextFrame(frames, command, payload));
    node.m_send.clear();

    // The queue is empty now.
    PeerTick(&node);
    BB_CHECK(node.m_send.empty());

    Cleanup(node);
    SetMockTime(0);
}

BB_TEST(peer_protocol_getpeers_answered_once) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    GetAddrMan().Clear();
    for (unsigned char i = 1; i <= 10; i++) {
        CAddress addr(MakeService(8, 1, 2, i), NODE_LEDGER, (uint32)TEST_NOW);
        BB_CHECK(GetAddrMan().Add(addr, MakeService(8, 9, 9, 9)));
    }
    BB_CHECK(PeerKnownAddressCount() == 10);

    CNode node(CSocket(), CService(), true);
    CompleteHandshake(node);

    BB_CHECK(DeliverEmpty(node, PEER_CMD_GETPEERS));
    CDataStream frames = Outgoing(node);
    std::string command;
    CDataStream payload;
    BB_CHECK(NextFrame(frames, command, payload));
    BB_CHECK_EQUAL_STR(command, "peers");
    // 23 percent of ten addresses, rounded up.
    uint64 count = ReadCompactSize(payload);
    BB_CHECK(count == 3);
    for (uint64 i = 0; i < count; i++) {
        CAddress addr;
        payload >> addr;
        CAddrInfo info;
        BB_CHECK(GetAddrMan().Lookup(addr.m_service, info));
    }
    BB_CHECK(payload.Good());
    BB_CHECK(payload.Empty());
    node.m_send.clear();

    // The same connection gets no second answer.
    BB_CHECK(DeliverEmpty(node, PEER_CMD_GETPEERS));
    BB_CHECK(node.m_send.empty());
    BB_CHECK(node.m_misbehavior == 0);

    GetAddrMan().Clear();
    Cleanup(node);
    SetMockTime(0);
}

BB_TEST(peer_protocol_peers_message) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    GetAddrMan().Clear();
    CNode node(CSocket(), MakeService(8, 9, 9, 9), true);
    CompleteHandshake(node);

    // Two usable addresses, one loopback, one stale.
    CDataStream payload;
    WriteCompactSize(payload, 4);
    payload << CAddress(MakeService(8, 1, 2, 3), NODE_LEDGER, (uint32)TEST_NOW);
    payload << CAddress(MakeService(8, 1, 2, 4), NODE_LEDGER, (uint32)(TEST_NOW - 3600));
    payload << CAddress(MakeService(127, 0, 0, 1), NODE_LEDGER, (uint32)TEST_NOW);
    payload << CAddress(MakeService(8, 1, 2, 5), NODE_LEDGER,
                        (uint32)(TEST_NOW - ADDR_MAX_AGE_SEC - 1));
    BB_CHECK(Deliver(node, PEER_CMD_PEERS, payload));
    BB_CHECK(GetAddrMan().Size() == 2);
    CAddrInfo info;
    BB_CHECK(GetAddrMan().Lookup(MakeService(8, 1, 2, 3), info));
    BB_CHECK(info.m_source == node.m_addr);
    BB_CHECK(node.m_misbehavior == 0);

    // An empty list is fine.
    CDataStream none;
    WriteCompactSize(none, 0);
    BB_CHECK(Deliver(node, PEER_CMD_PEERS, none));

    // More entries than allowed: scored without reading them.
    CDataStream tooMany;
    WriteCompactSize(tooMany, (uint64)MAX_ADDR_ENTRIES + 1);
    BB_CHECK(Deliver(node, PEER_CMD_PEERS, tooMany));
    BB_CHECK(node.m_misbehavior == PEER_SCORE_TOO_MANY_ADDRESSES);

    // A list shorter than its count is malformed.
    CDataStream truncated;
    WriteCompactSize(truncated, 2);
    truncated << CAddress(MakeService(8, 1, 2, 6), NODE_LEDGER, (uint32)TEST_NOW);
    BB_CHECK(!Deliver(node, PEER_CMD_PEERS, truncated));
    CDataStream noCount;
    BB_CHECK(!Deliver(node, PEER_CMD_PEERS, noCount));

    GetAddrMan().Clear();
    Cleanup(node);
    SetMockTime(0);
}

BB_TEST(peer_protocol_inventory_malformed) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    CNode node(CSocket(), CService(), true);
    CompleteHandshake(node);

    // Count above the limit.
    CDataStream tooMany;
    WriteCompactSize(tooMany, (uint64)MAX_INV_ENTRIES + 1);
    BB_CHECK(!Deliver(node, PEER_CMD_HAVE, tooMany));
    CDataStream tooManyWanted;
    WriteCompactSize(tooManyWanted, (uint64)MAX_INV_ENTRIES + 1);
    BB_CHECK(!Deliver(node, PEER_CMD_WANT, tooManyWanted));

    // Count larger than the list.
    CDataStream truncated;
    WriteCompactSize(truncated, 2);
    truncated << CInv(INV_TX, uint256(1));
    BB_CHECK(!Deliver(node, PEER_CMD_HAVE, truncated));
    CDataStream truncatedWanted;
    WriteCompactSize(truncatedWanted, 1);
    BB_CHECK(!Deliver(node, PEER_CMD_WANT, truncatedWanted));

    // Missing stop hash, truncated block and transaction.
    CDataStream locatorOnly;
    locatorOnly << CBlockLocator();
    BB_CHECK(!Deliver(node, PEER_CMD_GETCHAIN, locatorOnly));
    CDataStream shortBlock;
    shortBlock << (uint32)1;
    BB_CHECK(!Deliver(node, PEER_CMD_BLOCK, shortBlock));
    CDataStream shortTx;
    shortTx << (uint8)1;
    BB_CHECK(!Deliver(node, PEER_CMD_TX, shortTx));

    // A well-formed announcement is remembered as known to the peer even
    // while the ledger is closed; nothing is requested then.
    std::vector<CInv> inventory;
    inventory.push_back(CInv(INV_TX, uint256(77)));
    CDataStream have = InventoryPayload(inventory);
    BB_CHECK(Deliver(node, PEER_CMD_HAVE, have));
    BB_CHECK(node.m_knownInv.count(inventory[0]) == 1);
    BB_CHECK(node.m_send.empty());

    // Unknown commands are skipped without a penalty.
    BB_CHECK(DeliverEmpty(node, "nonsense"));
    BB_CHECK(node.m_misbehavior == 0);

    Cleanup(node);
    SetMockTime(0);
}

BB_TEST(peer_protocol_relay_queue) {
    PeerResetProtocolState();
    BB_CHECK(PeerPendingRelayCount() == 0);

    CInv first(INV_TX, uint256(1));
    PeerQueueRelay(first);
    BB_CHECK(PeerPendingRelayCount() == 1);
    // The same object is scheduled once.
    PeerQueueRelay(first);
    BB_CHECK(PeerPendingRelayCount() == 1);
    // Same hash, other kind: another object.
    PeerQueueRelay(CInv(INV_BLOCK, uint256(1)));
    BB_CHECK(PeerPendingRelayCount() == 2);

    PeerAnnounceTransaction(uint256(2));
    PeerAnnounceBlock(uint256(3));
    BB_CHECK(PeerPendingRelayCount() == 4);
    PeerAnnounceTransaction(uint256(2));
    BB_CHECK(PeerPendingRelayCount() == 4);

    // The listener schedules pool transactions.
    CPeerChainListener listener;
    CTransaction tx;
    tx.m_lockTime = 12345;
    listener.OnTransactionAccepted(tx);
    BB_CHECK(PeerPendingRelayCount() == 5);
    listener.OnBestChainChanged(NULL);
    BB_CHECK(PeerPendingRelayCount() == 5);

    // Draining hands everything to the nodes and empties the queue.
    PeerDrainRelayQueue();
    BB_CHECK(PeerPendingRelayCount() == 0);

    // The queue is bounded: at the limit the undelivered backlog goes.
    for (unsigned int i = 0; i < PEER_RELAY_QUEUE_MAX; i++) {
        PeerQueueRelay(CInv(INV_TX, uint256((uint64)(i + 1))));
    }
    BB_CHECK(PeerPendingRelayCount() == PEER_RELAY_QUEUE_MAX);
    PeerQueueRelay(CInv(INV_TX, uint256((uint64)PEER_RELAY_QUEUE_MAX + 1)));
    BB_CHECK(PeerPendingRelayCount() == 1);

    PeerResetProtocolState();
    BB_CHECK(PeerPendingRelayCount() == 0);
}

BB_TEST(peer_protocol_serves_the_ledger) {
    SelectParams(NETWORK_REGNET);
    std::string dir = TestTempDir("peer_protocol_ledger");
    SetDataDir(dir);
    ResetBlockStore();
    bool envOpen = GetDbEnv().Open(dir);
    BB_CHECK(envOpen);
    std::string error;
    bool chainOpen = envOpen && InitChain(&error);
    BB_CHECK(chainOpen);

    if (chainOpen) {
        uint256 genesis = Uint256FromHex(Params().m_genesisHashHex);
        BB_CHECK(!genesis.IsNull());
        BB_CHECK(ChainHeight() == 0);

        std::string command;
        CDataStream payload;
        std::vector<CInv> parsed;

        // A dialing node asks for addresses and for the chain after ours.
        {
            CNode dialing(CSocket(), MakeService(127, 0, 0, 1), false);
            PeerNodeConnected(&dialing);
            CDataStream hello = RemoteHello(PROTOCOL_VERSION, "/remote:1.0/");
            BB_CHECK(Deliver(dialing, PEER_CMD_HELLO, hello));
            dialing.m_send.clear();
            BB_CHECK(DeliverEmpty(dialing, PEER_CMD_WELCOME));
            CDataStream frames = Outgoing(dialing);
            BB_CHECK(NextFrame(frames, command, payload));
            BB_CHECK_EQUAL_STR(command, "getpeers");
            BB_CHECK(NextFrame(frames, command, payload));
            BB_CHECK_EQUAL_STR(command, "getchain");
            CBlockLocator locator;
            uint256 hashStop;
            payload >> locator;
            payload >> hashStop;
            BB_CHECK(payload.Good());
            BB_CHECK(payload.Empty());
            BB_CHECK(hashStop.IsNull());
            BB_CHECK(!locator.m_have.empty());
            if (!locator.m_have.empty()) {
                BB_CHECK(locator.m_have[locator.m_have.size() - 1] == genesis);
            }
            BB_CHECK(!NextFrame(frames, command, payload));
            PeerNodeDisconnected(&dialing);
        }

        CNode node(CSocket(), CService(), true);
        CompleteHandshake(node);
        BB_CHECK(node.IsReady());
        // The peer claims the same height as ours: nothing to ask for.
        BB_CHECK(node.m_send.empty());

        // Unknown block announced: it is requested. The first block is
        // known and is not.
        uint256 unknownHash(0x1234567890ULL);
        std::vector<CInv> announced;
        announced.push_back(CInv(INV_BLOCK, genesis));
        announced.push_back(CInv(INV_BLOCK, unknownHash));
        CDataStream have = InventoryPayload(announced);
        BB_CHECK(Deliver(node, PEER_CMD_HAVE, have));
        CDataStream frames = Outgoing(node);
        BB_CHECK(NextFrame(frames, command, payload));
        BB_CHECK_EQUAL_STR(command, "want");
        BB_CHECK(ParseInventory(payload, parsed));
        BB_CHECK(parsed.size() == 1);
        if (parsed.size() == 1) {
            BB_CHECK(parsed[0] == CInv(INV_BLOCK, unknownHash));
        }
        BB_CHECK(!NextFrame(frames, command, payload));
        node.m_send.clear();

        // Unknown transaction announced: requested as well.
        std::vector<CInv> announcedTx;
        announcedTx.push_back(CInv(INV_TX, unknownHash));
        CDataStream haveTx = InventoryPayload(announcedTx);
        BB_CHECK(Deliver(node, PEER_CMD_HAVE, haveTx));
        frames = Outgoing(node);
        BB_CHECK(NextFrame(frames, command, payload));
        BB_CHECK_EQUAL_STR(command, "want");
        BB_CHECK(ParseInventory(payload, parsed));
        BB_CHECK(parsed.size() == 1);
        node.m_send.clear();

        // The first block is served on request; unknown objects are not.
        std::vector<CInv> wanted;
        wanted.push_back(CInv(INV_BLOCK, unknownHash));
        wanted.push_back(CInv(INV_TX, unknownHash));
        wanted.push_back(CInv(INV_BLOCK, genesis));
        CDataStream want = InventoryPayload(wanted);
        BB_CHECK(Deliver(node, PEER_CMD_WANT, want));
        frames = Outgoing(node);
        BB_CHECK(NextFrame(frames, command, payload));
        BB_CHECK_EQUAL_STR(command, "block");
        CBlock block;
        payload >> block;
        BB_CHECK(payload.Good());
        BB_CHECK(payload.Empty());
        BB_CHECK(block.GetHash() == genesis);
        BB_CHECK(!NextFrame(frames, command, payload));
        node.m_send.clear();

        // Nothing follows the first block, so a chain request and a pool
        // request have empty answers.
        CDataStream getChain;
        getChain << CBlockLocator();
        getChain << uint256();
        BB_CHECK(Deliver(node, PEER_CMD_GETCHAIN, getChain));
        BB_CHECK(node.m_send.empty());
        BB_CHECK(node.m_hashContinue.IsNull());
        BB_CHECK(DeliverEmpty(node, PEER_CMD_GETPOOL));
        BB_CHECK(node.m_send.empty());

        // The block we already have is a duplicate, not an offence.
        CDataStream blockPayload;
        blockPayload << block;
        BB_CHECK(Deliver(node, PEER_CMD_BLOCK, blockPayload));
        BB_CHECK(node.m_misbehavior == 0);
        BB_CHECK(node.m_send.empty());
        BB_CHECK(ChainHeight() == 0);

        Cleanup(node);
    }

    if (chainOpen) {
        ShutdownChain();
    }
    if (envOpen) {
        GetDbEnv().Close();
    }
    SelectParams(NETWORK_MAIN);
    ResetBlockStore();
    TestRemoveDir(dir);
    ResetTimeSamples();
}
// clarify compact block fill
// rename lock ordering in net
// clean up tx relay filter
// consolidate chain reorg walk on 32-bit builds
