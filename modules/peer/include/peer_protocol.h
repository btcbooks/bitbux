#ifndef BITBUX_PEER_PROTOCOL_H
#define BITBUX_PEER_PROTOCOL_H

#include <string>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "core_data_stream.h"
#include "core_block_locator.h"
#include "net_inv.h"
#include "net_node.h"
#include "chain_listener.h"

// Names of the wire commands.
extern const char* const PEER_CMD_HELLO;
extern const char* const PEER_CMD_WELCOME;
extern const char* const PEER_CMD_PING;
extern const char* const PEER_CMD_PONG;
extern const char* const PEER_CMD_GETPEERS;
extern const char* const PEER_CMD_PEERS;
extern const char* const PEER_CMD_HAVE;
extern const char* const PEER_CMD_WANT;
extern const char* const PEER_CMD_GETCHAIN;
extern const char* const PEER_CMD_BLOCK;
extern const char* const PEER_CMD_TX;
extern const char* const PEER_CMD_GETPOOL;

// Announcements sent in one "have" message by the periodic flush.
static const size_t PEER_INV_FLUSH_BATCH = 1000;

// A node is dropped when a ping stayed unanswered for this many ping
// intervals.
static const int PEER_PING_TIMEOUT_INTERVALS = 3;

// Misbehavior scores.
static const int PEER_SCORE_BEFORE_HELLO = 10;
static const int PEER_SCORE_TOO_MANY_ADDRESSES = 20;
static const int PEER_SCORE_INVALID_BLOCK = 50;
static const int PEER_SCORE_INVALID_TX = 5;

// Announcements waiting to be handed to the nodes, and how long one may
// wait before it is considered stale.
static const size_t PEER_RELAY_QUEUE_MAX = 5000;
static const int64 PEER_RELAY_MAX_AGE_SEC = 60;

// Handler of one command. Returns false only for a malformed payload.
typedef bool (*PeerCommandHandler)(CNode* node, CDataStream& payload);

// One row of the dispatch table.
class CPeerCommand {
public:
    const char* m_name;
    PeerCommandHandler m_handler;

    // The command is only accepted once the handshake is complete.
    bool m_needsHandshake;
};

// Row of the dispatch table for a command; null when it is unknown.
const CPeerCommand* FindPeerCommand(const std::string& command);
unsigned int PeerCommandCount();

// Handlers given to the network layer.
bool PeerProcessMessage(CNode* node, const std::string& command, CDataStream& payload);
void PeerTick(CNode* node);
void PeerNodeConnected(CNode* node);
void PeerNodeDisconnected(CNode* node);

// Called when the handshake with a node completed in both directions.
void PeerNodeReady(CNode* node);

// Sends a "have" message, or several when there are more than batch
// entries.
void PeerSendInventory(CNode* node, const std::vector<CInv>& inventory, size_t batch);

// Sends a "getchain" request.
void PeerSendGetChain(CNode* node, const CBlockLocator& locator, const uint256& hashStop);

// Schedules an announcement for every ready node. Safe to call with
// g_chainLock held: it touches nothing of the network layer.
void PeerQueueRelay(const CInv& inv);
unsigned int PeerPendingRelayCount();

// Hands the scheduled announcements to the ready nodes. Called on the
// message thread.
void PeerDrainRelayQueue();

// Forgets the per-connection protocol state and the scheduled
// announcements.
void PeerResetProtocolState();

// Follows the ledger on behalf of the peer logic: new pool transactions
// and new tips are scheduled for announcement.
class CPeerChainListener : public CChainListener {
public:
    CPeerChainListener();
    virtual ~CPeerChainListener();

    virtual void OnTransactionAccepted(const CTransaction& tx);
    virtual void OnBlockConnected(const CBlock& block, const CBlockIndex* index);
    virtual void OnBlockDisconnected(const CBlock& block, const CBlockIndex* index);
    virtual void OnBestChainChanged(const CBlockIndex* tip);
};

// clarify shutdown sequence in the RPC path
// tighten key pool refill
// reorder miner policy check
// split compact block fill
// document peer handshake validation
#endif
