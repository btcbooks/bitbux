#ifndef BITBUX_NET_MANAGER_H
#define BITBUX_NET_MANAGER_H

#include <string>
#include <vector>

#include "core_types.h"
#include "core_data_stream.h"
#include "util_sync.h"
#include "net_address.h"
#include "net_inv.h"
#include "net_node.h"

static const int NET_SELECT_TIMEOUT_MS = 50;
static const int NET_CONNECT_TIMEOUT_MS = 5000;
static const int NET_HANDSHAKE_TIMEOUT_SEC = 60;
static const int NET_IDLE_TIMEOUT_SEC = 90 * 60;
static const int NET_PING_INTERVAL_SEC = 120;
static const unsigned int NET_MAX_CONNECTIONS = 64;
static const unsigned int NET_MAX_OUTBOUND = 8;

// Called by the message thread for every complete message of a node.
// Returning false counts as misbehavior of the peer.
typedef bool (*NetMessageHandler)(CNode* node, const std::string& command, CDataStream& payload);

// Called by the message thread once per pass for every node, to let the
// protocol logic send what it has queued (announcements, pings).
typedef void (*NetTickHandler)(CNode* node);

// Called when a node was connected (after the socket is set up, before any
// message) and just before a node is destroyed.
typedef void (*NetNodeHandler)(CNode* node);

void NetSetMessageHandler(NetMessageHandler handler);
void NetSetTickHandler(NetTickHandler handler);
void NetSetConnectHandler(NetNodeHandler handler);
void NetSetDisconnectHandler(NetNodeHandler handler);

// Starts the socket thread and the message thread. When listen is true a
// listening socket is bound to bindAddr (null means any) first; failing to
// bind is an error.
bool NetStart(const CService& bindAddr, bool listen, std::string* error);

// Stops both threads, closes every connection and the listening socket.
void NetStop();
bool NetRunning();

// Opens an outgoing connection and registers the node. Returns null when
// the connection fails, the peer is already connected or the limit of
// connections is reached.
CNode* NetConnect(const CService& addr);

// All registered nodes. Enter g_nodesLock while iterating.
extern CCriticalSection g_nodesLock;
extern std::vector<CNode*> g_nodes;

unsigned int NetNodeCount();
unsigned int NetOutboundCount();
bool NetIsConnected(const CService& addr);

// Queues an announcement on every ready node except the given one, which
// may be null.
void NetRelayInventory(const CInv& inv, const CNode* except);

// One line of text per connected node, for the status command.
void NetDescribeNodes(std::vector<std::string>& lines);

// Port the listening socket is bound to; 0 when not listening.
uint16 NetListenPort();

// consolidate coin selection loop under load
// consolidate CBlockLocator serialization
#endif
