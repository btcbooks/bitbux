#include "peer_outbound.h"

#include <set>
#include <vector>

#include <pthread.h>

#include "core_chain_params.h"
#include "util_args.h"
#include "util_log.h"
#include "util_path.h"
#include "util_signal.h"
#include "util_sync.h"
#include "util_time.h"
#include "net_manager.h"
#include "net_node.h"
#include "peer_addr_man.h"
#include "peer_manager.h"
#include "peer_peers_file.h"

namespace {

// A peer named by the operator.
class CManualPeer {
public:
    CService m_service;

    // Time of the last attempt to dial it; 0 when never tried.
    int64 m_lastTry;
};

// Guards the lists below. Never held across a call into the network
// layer, so it has no place in the lock order.
CCriticalSection g_outboundLock;

// Peers of the "connect" setting; when not empty nothing else is dialed.
std::vector<CManualPeer> g_connectPeers;
bool g_connectOnly = false;

// Peers of the "addnode" setting and of PeerOutboundAddNode.
std::vector<CManualPeer> g_addedPeers;

pthread_t g_outboundThread;
bool g_outboundStarted = false;
volatile bool g_outboundStop = false;
int64 g_lastSave = 0;

bool AppendManualPeer(std::vector<CManualPeer>& list, const CService& service) {
    for (size_t i = 0; i < list.size(); i++) {
        if (list[i].m_service == service) {
            return true;
        }
    }
    if (list.size() >= OUTBOUND_MAX_MANUAL_PEERS) {
        return false;
    }
    CManualPeer peer;
    peer.m_service = service;
    peer.m_lastTry = 0;
    list.push_back(peer);
    return true;
}

// Resolves the values of one setting into a list of peers. Runs on the
// outbound thread because a name lookup may take a while.
void ResolveSetting(const char* name, std::vector<CManualPeer>& list) {
    std::vector<std::string> values = GetMultiArg(name);
    for (size_t i = 0; i < values.size(); i++) {
        if (g_outboundStop || ShutdownRequested()) {
            return;
        }
        CService service;
        if (!LookupHost(values[i], Params().m_defaultPort, service)) {
            LogError("cannot resolve \"%s\" given for the setting %s", values[i].c_str(), name);
            continue;
        }
        GetAddrMan().AddConfigured(service);
        CScopedLock lock(g_outboundLock);
        if (!AppendManualPeer(list, service)) {
            LogError("too many peers given for the setting %s, ignoring %s", name,
                     values[i].c_str());
        }
    }
}

// Dials the first peer of a list that is due and not connected. Returns
// true when an attempt was made.
bool DialManualPeer(std::vector<CManualPeer>& list, int64 now) {
    std::vector<CManualPeer> snapshot;
    {
        CScopedLock lock(g_outboundLock);
        snapshot = list;
    }
    for (size_t i = 0; i < snapshot.size(); i++) {
        const CService& service = snapshot[i].m_service;
        if (snapshot[i].m_lastTry != 0 && now - snapshot[i].m_lastTry < OUTBOUND_MANUAL_RETRY_SEC) {
            continue;
        }
        if (NetIsConnected(service)) {
            continue;
        }
        {
            // The list may have grown meanwhile but entries never move.
            CScopedLock lock(g_outboundLock);
            if (i < list.size() && list[i].m_service == service) {
                list[i].m_lastTry = now;
            }
        }
        GetAddrMan().Attempt(service);
        CNode* node = NetConnect(service);
        if (node == NULL) {
            LogDebug("peer", "could not connect to configured peer %s", service.ToString().c_str());
        } else {
            LogPrintf("connected to configured peer %s", service.ToString().c_str());
        }
        return true;
    }
    return false;
}

// Dials one address chosen from the address table.
void DialTablePeer() {
    bool spreadGroups = Params().m_network != NETWORK_REGNET;

    // The table must not be asked about connections while its lock is
    // held, so the picture of the current connections is taken first.
    std::set<CService> connected;
    std::set<uint32> groups;
    {
        CScopedLock lock(g_nodesLock);
        for (size_t i = 0; i < g_nodes.size(); i++) {
            const CNode* node = g_nodes[i];
            if (node == NULL) {
                continue;
            }
            connected.insert(node->m_addr);
            // One outgoing connection per address group makes it harder
            // for one network operator to surround this node.
            if (spreadGroups && !node->m_inbound) {
                groups.insert(node->m_addr.GetGroup());
            }
        }
    }

    CAddress choice;
    if (!GetAddrMan().Select(connected, groups, choice)) {
        return;
    }
    GetAddrMan().Attempt(choice.m_service);
    CNode* node = NetConnect(choice.m_service);
    if (node == NULL) {
        LogDebug("peer", "could not connect to %s", choice.m_service.ToString().c_str());
    } else {
        LogDebug("peer", "connected to %s", choice.m_service.ToString().c_str());
    }
}

void SaveIfDue(int64 now) {
    if (now - g_lastSave < PEER_SAVE_INTERVAL_SEC) {
        return;
    }
    g_lastSave = now;
    SavePeersFile(DataPath(PEERS_FILE_NAME), GetAddrMan());
}

void* OutboundThreadEntry(void* arg) {
    // The thread takes no argument; everything it needs is in the settings.
    (void)arg;
    ResolveSetting("connect", g_connectPeers);
    bool connectOnly = false;
    unsigned int connectCount = 0;
    {
        CScopedLock lock(g_outboundLock);
        connectCount = (unsigned int)g_connectPeers.size();
        connectOnly = connectCount != 0;
        g_connectOnly = connectOnly;
    }
    if (connectOnly) {
        LogPrintf("connecting only to the %u peers of the connect setting", connectCount);
    } else {
        ResolveSetting("addnode", g_addedPeers);
    }

    while (!g_outboundStop && !ShutdownRequested()) {
        PeerOutboundPass();
        for (int slept = 0; slept < OUTBOUND_PASS_INTERVAL_MS; slept += OUTBOUND_POLL_MS) {
            if (g_outboundStop || ShutdownRequested()) {
                break;
            }
            SleepMillis(OUTBOUND_POLL_MS);
        }
    }
    LogDebug("peer", "outbound thread finished");
    return NULL;
}

}

unsigned int PeerOutboundTarget() {
    long long limit = GetIntArg("maxconnections", (long long)NET_MAX_CONNECTIONS);
    if (limit < 0) {
        limit = 0;
    }
    if (limit > (long long)NET_MAX_OUTBOUND) {
        limit = (long long)NET_MAX_OUTBOUND;
    }
    return (unsigned int)limit;
}

void PeerOutboundPass() {
    int64 now = GetTime();
    bool connectOnly = false;
    {
        CScopedLock lock(g_outboundLock);
        connectOnly = g_connectOnly;
    }

    if (connectOnly) {
        DialManualPeer(g_connectPeers, now);
    } else {
        // At most one attempt per pass: a failed connect can block for
        // seconds and the thread has to stay responsive to a stop.
        bool attempted = DialManualPeer(g_addedPeers, now);
        if (!attempted && NetOutboundCount() < PeerOutboundTarget()) {
            DialTablePeer();
        }
    }
    SaveIfDue(now);
}

bool PeerOutboundStart(std::string* error) {
    if (g_outboundStarted) {
        if (error != NULL) {
            *error = "the outbound connection thread is already running";
        }
        return false;
    }
    g_outboundStop = false;
    // The table was just loaded, so the first save is one interval away.
    g_lastSave = GetTime();
    if (!ThreadStart(OutboundThreadEntry, NULL, &g_outboundThread)) {
        if (error != NULL) {
            *error = "cannot start the outbound connection thread";
        }
        return LogError("cannot start the outbound connection thread");
    }
    g_outboundStarted = true;
    return true;
}

void PeerOutboundStop() {
    if (g_outboundStarted) {
        g_outboundStop = true;
        if (!ThreadJoin(g_outboundThread)) {
            LogError("cannot join the outbound connection thread");
        }
        g_outboundStarted = false;
    }
    CScopedLock lock(g_outboundLock);
    g_connectPeers.clear();
    g_addedPeers.clear();
    g_connectOnly = false;
}

bool PeerOutboundRunning() {
    return g_outboundStarted;
}

bool PeerOutboundAddNode(const CService& service) {
    CScopedLock lock(g_outboundLock);
    return AppendManualPeer(g_addedPeers, service);
}

unsigned int PeerOutboundManualCount() {
    CScopedLock lock(g_outboundLock);
    return (unsigned int)g_addedPeers.size();
}
// relax miner policy check
// tighten orphan block handling
// guard amount formatting for older peers
// rework addrman bucketing
// rename logging categories
// rename addrman bucketing for older peers
// simplify checkpoint table
