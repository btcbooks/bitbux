#include "peer_protocol.h"

#include <set>

#include "core_chain_params.h"
#include "core_limits.h"
#include "core_serialize.h"
#include "crypto_random.h"
#include "util_log.h"
#include "util_sync.h"
#include "util_time.h"
#include "block_block.h"
#include "tx_transaction.h"
#include "chain_accept.h"
#include "chain_locator.h"
#include "chain_mempool.h"
#include "chain_state.h"
#include "net_address.h"
#include "net_manager.h"
#include "peer_addr_man.h"
#include "peer_handshake.h"

const char* const PEER_CMD_HELLO = "hello";
const char* const PEER_CMD_WELCOME = "welcome";
const char* const PEER_CMD_PING = "ping";
const char* const PEER_CMD_PONG = "pong";
const char* const PEER_CMD_GETPEERS = "getpeers";
const char* const PEER_CMD_PEERS = "peers";
const char* const PEER_CMD_HAVE = "have";
const char* const PEER_CMD_WANT = "want";
const char* const PEER_CMD_GETCHAIN = "getchain";
const char* const PEER_CMD_BLOCK = "block";
const char* const PEER_CMD_TX = "tx";
const char* const PEER_CMD_GETPOOL = "getpool";

namespace {

// Most entries reserved up front for a count read from the wire; larger
// lists grow as their entries actually arrive.
const size_t PARSE_RESERVE_LIMIT = 1024;

// An announcement waiting for the message thread.
class CRelayItem {
public:
    CInv m_inv;
    int64 m_time;
};

// Announcements scheduled by the chain listener. The listener runs with
// g_chainLock held, while the message thread holds g_nodesLock when it
// calls into the chain; touching the nodes from the listener would take
// the two locks in the opposite order. The listener therefore only appends
// here, under a lock of its own that is never held across a call into
// another module, and the message thread hands the entries to the nodes.
CCriticalSection g_relayLock;
std::vector<CRelayItem> g_relayQueue;

// Nodes whose "getpeers" was already answered on this connection.
CCriticalSection g_answeredLock;
std::set<const CNode*> g_answeredPeers;

uint64 FreshPingNonce() {
    // Zero means "no ping outstanding" in CNode::m_pingNonce.
    uint64 nonce = RandomUint64();
    while (nonce == 0) {
        nonce = RandomUint64();
    }
    return nonce;
}

// Reads a count-prefixed inventory list. Fails on a truncated list and on
// a count above MAX_INV_ENTRIES.
bool ReadInventoryList(CDataStream& payload, std::vector<CInv>& out) {
    out.clear();
    uint64 count = ReadCompactSize(payload);
    if (!payload.Good() || count > MAX_INV_ENTRIES) {
        return false;
    }
    out.reserve(count < PARSE_RESERVE_LIMIT ? (size_t)count : PARSE_RESERVE_LIMIT);
    for (uint64 i = 0; i < count; i++) {
        CInv inv;
        payload >> inv;
        if (!payload.Good()) {
            return false;
        }
        out.push_back(inv);
    }
    return true;
}

bool HandlePing(CNode* node, CDataStream& payload) {
    uint64 nonce = 0;
    payload >> nonce;
    if (!payload.Good()) {
        return false;
    }
    CDataStream reply;
    reply << nonce;
    node->PushMessage(PEER_CMD_PONG, reply);
    return true;
}

bool HandlePong(CNode* node, CDataStream& payload) {
    uint64 nonce = 0;
    payload >> nonce;
    if (!payload.Good()) {
        return false;
    }
    if (node->m_pingNonce != 0 && nonce == node->m_pingNonce) {
        node->m_pingNonce = 0;
    } else {
        LogDebug("peer", "unexpected pong from %s", node->m_addr.ToString().c_str());
    }
    return true;
}

bool HandleGetPeers(CNode* node, CDataStream& payload) {
    if (!payload.Empty()) {
        LogDebug("peer", "getpeers of %s carries %u unexpected bytes",
                 node->m_addr.ToString().c_str(), (unsigned int)payload.Size());
    }
    // One answer per connection: repeated requests would let a peer map
    // the whole address table.
    {
        CScopedLock lock(g_answeredLock);
        if (!g_answeredPeers.insert(node).second) {
            LogDebug("peer", "ignoring repeated getpeers from %s", node->m_addr.ToString().c_str());
            return true;
        }
    }

    std::vector<CAddress> addresses;
    GetAddrMan().GetAddresses(addresses, MAX_ADDR_ENTRIES);
    CDataStream reply;
    WriteCompactSize(reply, (uint64)addresses.size());
    for (size_t i = 0; i < addresses.size(); i++) {
        reply << addresses[i];
    }
    node->PushMessage(PEER_CMD_PEERS, reply);
    LogDebug("peer", "sent %u addresses to %s", (unsigned int)addresses.size(),
             node->m_addr.ToString().c_str());
    return true;
}

bool HandlePeers(CNode* node, CDataStream& payload) {
    uint64 count = ReadCompactSize(payload);
    if (!payload.Good()) {
        return false;
    }
    if (count > MAX_ADDR_ENTRIES) {
        node->Misbehaving(PEER_SCORE_TOO_MANY_ADDRESSES, "too many addresses in one message");
        return true;
    }
    std::vector<CAddress> addresses;
    addresses.reserve((size_t)count);
    for (uint64 i = 0; i < count; i++) {
        CAddress addr;
        payload >> addr;
        if (!payload.Good()) {
            return false;
        }
        addresses.push_back(addr);
    }

    // The table itself refuses addresses that are not routable and times
    // that are stale or in the future.
    unsigned int added = 0;
    for (size_t i = 0; i < addresses.size(); i++) {
        if (GetAddrMan().Add(addresses[i], node->m_addr)) {
            added++;
        }
    }
    LogDebug("peer", "%u addresses from %s, %u new", (unsigned int)addresses.size(),
             node->m_addr.ToString().c_str(), added);
    return true;
}

bool HandleHave(CNode* node, CDataStream& payload) {
    std::vector<CInv> inventory;
    if (!ReadInventoryList(payload, inventory)) {
        return false;
    }
    for (size_t i = 0; i < inventory.size(); i++) {
        node->AddKnownInventory(inventory[i]);
    }
    if (!ChainInitialized()) {
        return true;
    }

    std::vector<CInv> wanted;
    bool orphanSeen = false;
    uint256 orphanRoot;
    for (size_t i = 0; i < inventory.size(); i++) {
        const CInv& inv = inventory[i];
        if (inv.m_type == INV_TX) {
            CTransaction known;
            int height = 0;
            if (!MempoolContains(inv.m_hash) && !FindTransaction(inv.m_hash, known, &height)) {
                wanted.push_back(inv);
            }
        } else if (inv.m_type == INV_BLOCK) {
            if (LookupBlockIndex(inv.m_hash) != NULL) {
                continue;
            }
            if (IsOrphanBlock(inv.m_hash)) {
                // We hold the block but not its ancestors: ask for the gap.
                orphanSeen = true;
                orphanRoot = GetOrphanRoot(inv.m_hash);
            } else {
                wanted.push_back(inv);
            }
        } else {
            LogDebug("peer", "unknown inventory type %u from %s", inv.m_type,
                     node->m_addr.ToString().c_str());
        }
    }

    if (!wanted.empty()) {
        CDataStream request;
        WriteCompactSize(request, (uint64)wanted.size());
        for (size_t i = 0; i < wanted.size(); i++) {
            request << wanted[i];
        }
        node->PushMessage(PEER_CMD_WANT, request);
    }
    // The chain request goes out after the object request, so that its
    // answer arrives when the blocks asked for above were already handled.
    if (orphanSeen) {
        PeerSendGetChain(node, GetLocator(NULL), orphanRoot);
    }
    return true;
}

void ServeBlock(CNode* node, const uint256& hash) {
    CBlockIndex* index = LookupBlockIndex(hash);
    if (index != NULL) {
        CBlock block;
        if (ReadBlock(index, block)) {
            CDataStream reply;
            reply << block;
            node->PushMessage(PEER_CMD_BLOCK, reply);
        } else {
            LogError("cannot read block %s for %s", hash.GetHex().c_str(),
                     node->m_addr.ToString().c_str());
        }
    }

    // The peer just asked for the last block of a limited "getchain"
    // answer: announcing the tip makes it ask for the next part.
    if (!node->m_hashContinue.IsNull() && hash == node->m_hashContinue) {
        node->m_hashContinue.SetNull();
        CBlockIndex* tip = ChainTip();
        if (tip != NULL) {
            std::vector<CInv> announce;
            announce.push_back(CInv(INV_BLOCK, tip->m_hash));
            PeerSendInventory(node, announce, PEER_INV_FLUSH_BATCH);
        }
    }
}

void ServeTransaction(CNode* node, const uint256& hash) {
    CTransaction tx;
    if (!MempoolLookup(hash, tx)) {
        LogDebug("peer", "%s wants transaction %s which is not in the pool",
                 node->m_addr.ToString().c_str(), hash.GetHex().c_str());
        return;
    }
    CDataStream reply;
    reply << tx;
    node->PushMessage(PEER_CMD_TX, reply);
}

bool HandleWant(CNode* node, CDataStream& payload) {
    std::vector<CInv> inventory;
    if (!ReadInventoryList(payload, inventory)) {
        return false;
    }
    if (!ChainInitialized()) {
        return true;
    }
    for (size_t i = 0; i < inventory.size(); i++) {
        // PushMessage gives up on a peer that does not read fast enough;
        // there is no point in loading more blocks for it.
        if (node->m_disconnect) {
            break;
        }
        const CInv& inv = inventory[i];
        if (inv.m_type == INV_BLOCK) {
            ServeBlock(node, inv.m_hash);
        } else if (inv.m_type == INV_TX) {
            ServeTransaction(node, inv.m_hash);
        } else {
            LogDebug("peer", "unknown inventory type %u wanted by %s", inv.m_type,
                     node->m_addr.ToString().c_str());
        }
    }
    return true;
}

bool HandleGetChain(CNode* node, CDataStream& payload) {
    CBlockLocator locator;
    uint256 hashStop;
    payload >> locator;
    payload >> hashStop;
    if (!payload.Good()) {
        return false;
    }
    if (!ChainInitialized()) {
        return true;
    }
    CBlockIndex* fork = FindFork(locator);
    if (fork == NULL) {
        return true;
    }

    // Walk the best chain forward from the block after the fork point.
    std::vector<CInv> inventory;
    int height = fork->m_height + 1;
    for (;;) {
        CBlockIndex* index = ChainAt(height);
        if (index == NULL) {
            break;
        }
        inventory.push_back(CInv(INV_BLOCK, index->m_hash));
        if (index->m_hash == hashStop) {
            break;
        }
        if (inventory.size() >= MAX_GETBLOCKS_RESULTS) {
            // More follows; ServeBlock continues when this one is fetched.
            node->m_hashContinue = index->m_hash;
            break;
        }
        height++;
    }
    LogDebug("peer", "getchain from %s: %u blocks after height %d", node->m_addr.ToString().c_str(),
             (unsigned int)inventory.size(), fork->m_height);
    if (!inventory.empty()) {
        PeerSendInventory(node, inventory, MAX_INV_ENTRIES);
    }
    return true;
}

bool HandleBlock(CNode* node, CDataStream& payload) {
    CBlock block;
    payload >> block;
    if (!payload.Good()) {
        return false;
    }
    uint256 hash = block.GetHash();
    node->AddKnownInventory(CInv(INV_BLOCK, hash));
    if (!ChainInitialized()) {
        return true;
    }

    int result = BLOCK_RESULT_ERROR;
    std::string reason;
    ProcessBlock(block, &result, &reason);
    if (result == BLOCK_RESULT_ACCEPTED || result == BLOCK_RESULT_DUPLICATE) {
        LogDebug("peer", "block %s from %s: %s", hash.GetHex().c_str(),
                 node->m_addr.ToString().c_str(),
                 result == BLOCK_RESULT_ACCEPTED ? "accepted" : "already known");
    } else if (result == BLOCK_RESULT_ORPHAN) {
        // Ask for everything between our chain and the earliest block of
        // the orphan branch.
        PeerSendGetChain(node, GetLocator(NULL), GetOrphanRoot(hash));
    } else if (result == BLOCK_RESULT_INVALID) {
        LogPrintf("invalid block %s from %s: %s", hash.GetHex().c_str(),
                  node->m_addr.ToString().c_str(), reason.c_str());
        node->Misbehaving(PEER_SCORE_INVALID_BLOCK, "invalid block");
    } else {
        LogError("block %s from %s could not be stored: %s", hash.GetHex().c_str(),
                 node->m_addr.ToString().c_str(), reason.c_str());
    }
    return true;
}

bool HandleTx(CNode* node, CDataStream& payload) {
    CTransaction tx;
    payload >> tx;
    if (!payload.Good()) {
        return false;
    }
    uint256 hash = tx.GetHash();
    node->AddKnownInventory(CInv(INV_TX, hash));
    if (!ChainInitialized()) {
        return true;
    }

    // A transaction we already hold would be refused as a double spend of
    // itself; that is not the fault of the peer.
    CTransaction known;
    int height = 0;
    if (MempoolContains(hash) || FindTransaction(hash, known, &height)) {
        return true;
    }

    bool missingInputs = false;
    std::string reason;
    if (AcceptToMemoryPool(tx, &missingInputs, &reason)) {
        // The chain listener schedules the announcement to the other nodes.
        LogDebug("peer", "transaction %s from %s accepted", hash.GetHex().c_str(),
                 node->m_addr.ToString().c_str());
    } else if (missingInputs) {
        LogDebug("peer", "transaction %s from %s spends unknown outputs", hash.GetHex().c_str(),
                 node->m_addr.ToString().c_str());
    } else {
        LogDebug("peer", "transaction %s from %s refused: %s", hash.GetHex().c_str(),
                 node->m_addr.ToString().c_str(), reason.c_str());
        node->Misbehaving(PEER_SCORE_INVALID_TX, "invalid transaction");
    }
    return true;
}

bool HandleGetPool(CNode* node, CDataStream& payload) {
    if (!payload.Empty()) {
        LogDebug("peer", "getpool of %s carries %u unexpected bytes",
                 node->m_addr.ToString().c_str(), (unsigned int)payload.Size());
    }
    if (!ChainInitialized()) {
        return true;
    }
    std::vector<uint256> hashes;
    MempoolHashes(hashes);
    std::vector<CInv> inventory;
    inventory.reserve(hashes.size());
    for (size_t i = 0; i < hashes.size(); i++) {
        inventory.push_back(CInv(INV_TX, hashes[i]));
    }
    if (!inventory.empty()) {
        PeerSendInventory(node, inventory, MAX_INV_ENTRIES);
    }
    return true;
}

// Dispatch table. "hello" and "welcome" make up the handshake itself;
// everything else waits for it.
const CPeerCommand PEER_COMMANDS[] = {
    { PEER_CMD_HELLO, HandleHello, false },
    { PEER_CMD_WELCOME, HandleWelcome, false },
    { PEER_CMD_PING, HandlePing, true },
    { PEER_CMD_PONG, HandlePong, true },
    { PEER_CMD_GETPEERS, HandleGetPeers, true },
    { PEER_CMD_PEERS, HandlePeers, true },
    { PEER_CMD_HAVE, HandleHave, true },
    { PEER_CMD_WANT, HandleWant, true },
    { PEER_CMD_GETCHAIN, HandleGetChain, true },
    { PEER_CMD_BLOCK, HandleBlock, true },
    { PEER_CMD_TX, HandleTx, true },
    { PEER_CMD_GETPOOL, HandleGetPool, true }
};

const unsigned int PEER_COMMAND_COUNT = sizeof(PEER_COMMANDS) / sizeof(PEER_COMMANDS[0]);

// Sends a ping when one is due and drops a node that stopped answering.
void CheckPing(CNode* node, int64 now) {
    if (node->m_pingNonce != 0) {
        int64 limit = (int64)NET_PING_INTERVAL_SEC * PEER_PING_TIMEOUT_INTERVALS;
        if (now - node->m_lastPingSent > limit) {
            LogPrintf("peer %s did not answer a ping for %d seconds, disconnecting",
                      node->m_addr.ToString().c_str(), (int)(now - node->m_lastPingSent));
            node->Disconnect();
        }
        return;
    }
    if (now - node->m_lastPingSent < NET_PING_INTERVAL_SEC) {
        return;
    }
    node->m_pingNonce = FreshPingNonce();
    node->m_lastPingSent = now;
    CDataStream payload;
    payload << node->m_pingNonce;
    node->PushMessage(PEER_CMD_PING, payload);
}

}

const CPeerCommand* FindPeerCommand(const std::string& command) {
    for (unsigned int i = 0; i < PEER_COMMAND_COUNT; i++) {
        if (command == PEER_COMMANDS[i].m_name) {
            return &PEER_COMMANDS[i];
        }
    }
    return NULL;
}

unsigned int PeerCommandCount() {
    return PEER_COMMAND_COUNT;
}

bool PeerProcessMessage(CNode* node, const std::string& command, CDataStream& payload) {
    if (node == NULL) {
        return true;
    }
    // Nothing is accepted from a peer that has not introduced itself.
    if (!node->m_gotVersion && command != PEER_CMD_HELLO) {
        LogDebug("peer", "%s sent \"%s\" before hello", node->m_addr.ToString().c_str(),
                 command.c_str());
        node->Misbehaving(PEER_SCORE_BEFORE_HELLO, "message before hello");
        return true;
    }
    const CPeerCommand* entry = FindPeerCommand(command);
    if (entry == NULL) {
        LogDebug("peer", "ignoring unknown command \"%s\" from %s", command.c_str(),
                 node->m_addr.ToString().c_str());
        return true;
    }
    if (entry->m_needsHandshake && !node->IsReady()) {
        LogDebug("peer", "%s sent \"%s\" before the handshake completed",
                 node->m_addr.ToString().c_str(), command.c_str());
        node->Misbehaving(PEER_SCORE_BEFORE_HELLO, "message before the handshake completed");
        return true;
    }
    return entry->m_handler(node, payload);
}

void PeerNodeConnected(CNode* node) {
    if (node == NULL) {
        return;
    }
    // The side that opened the connection speaks first.
    if (!node->m_inbound) {
        SendHello(node);
    } else {
        LogDebug("peer", "accepted connection from %s", node->m_addr.ToString().c_str());
    }
}

void PeerNodeDisconnected(CNode* node) {
    if (node == NULL) {
        return;
    }
    CScopedLock lock(g_answeredLock);
    g_answeredPeers.erase(node);
}

void PeerNodeReady(CNode* node) {
    LogDebug("peer", "handshake with %s complete", node->m_addr.ToString().c_str());

    if (!node->m_inbound && !node->m_requestedAddresses) {
        node->m_requestedAddresses = true;
        node->PushMessage(PEER_CMD_GETPEERS);
    }

    // The side that dialed always asks for the chain of the other side.
    // The accepting side asks as well when the peer claims a longer chain,
    // otherwise it would only learn about it with the next new block.
    if (ChainInitialized() && (!node->m_inbound || node->m_startHeight > ChainHeight())) {
        PeerSendGetChain(node, GetLocator(NULL), uint256());
    }
}

void PeerSendInventory(CNode* node, const std::vector<CInv>& inventory, size_t batch) {
    if (batch == 0 || batch > MAX_INV_ENTRIES) {
        batch = MAX_INV_ENTRIES;
    }
    size_t pos = 0;
    while (pos < inventory.size()) {
        size_t count = inventory.size() - pos;
        if (count > batch) {
            count = batch;
        }
        CDataStream payload;
        WriteCompactSize(payload, (uint64)count);
        for (size_t i = 0; i < count; i++) {
            payload << inventory[pos + i];
        }
        node->PushMessage(PEER_CMD_HAVE, payload);
        pos += count;
    }
}

void PeerSendGetChain(CNode* node, const CBlockLocator& locator, const uint256& hashStop) {
    CDataStream payload;
    payload << locator;
    payload << hashStop;
    node->PushMessage(PEER_CMD_GETCHAIN, payload);
}

void PeerQueueRelay(const CInv& inv) {
    CRelayItem item;
    item.m_inv = inv;
    item.m_time = GetTime();

    CScopedLock lock(g_relayLock);
    for (size_t i = 0; i < g_relayQueue.size(); i++) {
        if (g_relayQueue[i].m_inv == inv) {
            return;
        }
    }
    if (g_relayQueue.size() >= PEER_RELAY_QUEUE_MAX) {
        // Nobody has drained the queue for a long time, which means that
        // no peer is connected; the old entries are of no use to anyone.
        LogDebug("peer", "dropping %u undelivered announcements",
                 (unsigned int)g_relayQueue.size());
        g_relayQueue.clear();
    }
    g_relayQueue.push_back(item);
}

unsigned int PeerPendingRelayCount() {
    CScopedLock lock(g_relayLock);
    return (unsigned int)g_relayQueue.size();
}

void PeerDrainRelayQueue() {
    std::vector<CRelayItem> pending;
    {
        CScopedLock lock(g_relayLock);
        pending.swap(g_relayQueue);
    }
    if (pending.empty()) {
        return;
    }

    // The message thread already holds g_nodesLock when it calls the tick
    // handler; the lock is recursive, and entering it here keeps the
    // function correct for any other caller. g_relayLock was released
    // above and g_chainLock is not held on this path.
    int64 now = GetTime();
    CScopedLock lock(g_nodesLock);
    for (size_t i = 0; i < pending.size(); i++) {
        if (now - pending[i].m_time > PEER_RELAY_MAX_AGE_SEC) {
            continue;
        }
        for (size_t n = 0; n < g_nodes.size(); n++) {
            CNode* node = g_nodes[n];
            if (node != NULL && node->IsReady() && !node->m_disconnect) {
                node->QueueInventory(pending[i].m_inv);
            }
        }
    }
}

void PeerTick(CNode* node) {
    if (node == NULL) {
        return;
    }
    // Scheduled announcements are distributed even when this particular
    // node is not ready, so that they do not wait for a later pass.
    PeerDrainRelayQueue();

    if (!node->IsReady() || node->m_disconnect) {
        return;
    }

    std::vector<CInv> inventory;
    node->TakeInventory(inventory);
    if (!inventory.empty()) {
        PeerSendInventory(node, inventory, PEER_INV_FLUSH_BATCH);
        for (size_t i = 0; i < inventory.size(); i++) {
            node->AddKnownInventory(inventory[i]);
        }
    }

    CheckPing(node, GetTime());
}

void PeerResetProtocolState() {
    {
        CScopedLock lock(g_relayLock);
        g_relayQueue.clear();
    }
    {
        CScopedLock lock(g_answeredLock);
        g_answeredPeers.clear();
    }
    ClearLocalNonces();
}

CPeerChainListener::CPeerChainListener() {
}

CPeerChainListener::~CPeerChainListener() {
}

void CPeerChainListener::OnTransactionAccepted(const CTransaction& tx) {
    PeerQueueRelay(CInv(INV_TX, tx.GetHash()));
}

void CPeerChainListener::OnBlockConnected(const CBlock& block, const CBlockIndex* index) {
    // Single blocks are not announced; the new tip is, once per change of
    // the best chain.
    if (index != NULL) {
        LogDebug("peer", "block %s connected at height %d with %u transactions",
                 index->m_hash.GetHex().c_str(), index->m_height, (unsigned int)block.m_vtx.size());
    }
}

void CPeerChainListener::OnBlockDisconnected(const CBlock& block, const CBlockIndex* index) {
    if (index != NULL) {
        LogDebug("peer", "block %s with %u transactions left the best chain at height %d",
                 index->m_hash.GetHex().c_str(), (unsigned int)block.m_vtx.size(), index->m_height);
    }
}

void CPeerChainListener::OnBestChainChanged(const CBlockIndex* tip) {
    if (tip == NULL) {
        return;
    }
    // While catching up the tip is old news to everybody else.
    if (IsInitialBlockDownload()) {
        return;
    }
    PeerQueueRelay(CInv(INV_BLOCK, tip->m_hash));
}
// simplify hd key derivation
// rework version message parse
// consolidate wallet key encryption during reindex
// optimize script cache in the p2p layer
// tidy OpenSSL RAND seeding
// consolidate checkqueue batching on shutdown
