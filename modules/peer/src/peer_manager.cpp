#include "peer_manager.h"

#include "core_chain_params.h"
#include "util_args.h"
#include "util_log.h"
#include "util_path.h"
#include "util_sync.h"
#include "chain_listener.h"
#include "net_address.h"
#include "net_inv.h"
#include "net_manager.h"
#include "peer_addr_man.h"
#include "peer_outbound.h"
#include "peer_peers_file.h"
#include "peer_protocol.h"
#include "peer_seeds.h"

const char* const PEERS_FILE_NAME = "peers.dat";
const char* const SEEDS_FILE_NAME = "seeds.txt";

namespace {

const long long PORT_MIN = 1;
const long long PORT_MAX = 65535;

// Guards the running flag against concurrent start and stop requests.
CCriticalSection g_peerLock;
bool g_peerRunning = false;

CPeerChainListener g_peerListener;

bool Fail(std::string* error, const std::string& text) {
    if (error != NULL) {
        *error = text;
    }
    return LogError("%s", text.c_str());
}

void RegisterHandlers() {
    NetSetMessageHandler(PeerProcessMessage);
    NetSetTickHandler(PeerTick);
    NetSetConnectHandler(PeerNodeConnected);
    NetSetDisconnectHandler(PeerNodeDisconnected);
    RegisterChainListener(&g_peerListener);
}

void UnregisterHandlers() {
    UnregisterChainListener(&g_peerListener);
    NetSetMessageHandler(NULL);
    NetSetTickHandler(NULL);
    NetSetConnectHandler(NULL);
    NetSetDisconnectHandler(NULL);
}

// Builds the address the listening socket is bound to from the settings
// "bind" and "port".
bool ReadBindAddress(CService& bindAddr, std::string* error) {
    long long port = GetIntArg("port", (long long)Params().m_defaultPort);
    if (port < PORT_MIN || port > PORT_MAX) {
        return Fail(error, StrFormat("the port setting %lld is out of range", port));
    }
    // The all-zero address stands for every local interface.
    bindAddr.SetNull();
    std::string bindText = GetArg("bind", "");
    if (!bindText.empty()) {
        if (!LookupHost(bindText, (uint16)port, bindAddr)) {
            return Fail(error, "cannot resolve the bind setting \"" + bindText + "\"");
        }
    }
    bindAddr.m_port = (uint16)port;
    return true;
}

}

bool PeerStart(std::string* error) {
    CScopedLock lock(g_peerLock);
    if (g_peerRunning) {
        return Fail(error, "the peer-to-peer service is already running");
    }

    CService bindAddr;
    if (!ReadBindAddress(bindAddr, error)) {
        return false;
    }
    bool listen = GetBoolArg("listen", true);

    // A damaged peers.dat is journaled by the loader and the node simply
    // starts from its seeds.
    CAddrMan& table = GetAddrMan();
    table.Clear();
    LoadPeersFile(DataPath(PEERS_FILE_NAME), table);
    LoadSeeds(DataPath(SEEDS_FILE_NAME), table);

    PeerResetProtocolState();
    RegisterHandlers();

    std::string netError;
    if (!NetStart(bindAddr, listen, &netError)) {
        UnregisterHandlers();
        return Fail(error, "cannot start the network layer: " + netError);
    }

    std::string outboundError;
    if (!PeerOutboundStart(&outboundError)) {
        NetStop();
        UnregisterHandlers();
        return Fail(error, outboundError);
    }

    g_peerRunning = true;
    LogPrintf("peer-to-peer service started on the %s network, port %u, %s, %u known addresses",
              Params().m_name, (unsigned int)bindAddr.m_port,
              listen ? "accepting connections" : "not accepting connections",
              (unsigned int)table.Size());
    return true;
}

void PeerStop() {
    CScopedLock lock(g_peerLock);
    if (!g_peerRunning) {
        return;
    }
    // The dialing thread goes first so that no connection is opened while
    // the network layer shuts down.
    PeerOutboundStop();
    NetStop();
    UnregisterHandlers();
    SavePeersFile(DataPath(PEERS_FILE_NAME), GetAddrMan());
    PeerResetProtocolState();
    g_peerRunning = false;
    LogPrintf("peer-to-peer service stopped");
}

bool PeerRunning() {
    CScopedLock lock(g_peerLock);
    return g_peerRunning;
}

bool PeerAddNode(const std::string& hostPort, std::string* error) {
    CService service;
    if (!LookupHost(hostPort, Params().m_defaultPort, service) || service.m_port == 0) {
        return Fail(error, "cannot resolve the peer address \"" + hostPort + "\"");
    }

    // Remember the address first: it stays known and is dialed again by
    // the outbound thread even when the connection below fails.
    GetAddrMan().AddConfigured(service);
    if (!PeerOutboundAddNode(service)) {
        return Fail(error, "the list of configured peers is full");
    }

    if (!PeerRunning()) {
        return Fail(error, "the peer-to-peer service is not running; " + service.ToString() +
                    " was remembered");
    }
    if (NetIsConnected(service)) {
        return true;
    }
    GetAddrMan().Attempt(service);
    if (NetConnect(service) == NULL) {
        return Fail(error, "cannot connect to " + service.ToString() +
                    "; the address was remembered and is tried again");
    }
    LogPrintf("connected to %s on request", service.ToString().c_str());
    return true;
}

unsigned int PeerKnownAddressCount() {
    return (unsigned int)GetAddrMan().Size();
}

void PeerAnnounceTransaction(const uint256& hash) {
    // Goes through the relay queue because callers may hold g_chainLock.
    PeerQueueRelay(CInv(INV_TX, hash));
}

void PeerAnnounceBlock(const uint256& hash) {
    PeerQueueRelay(CInv(INV_BLOCK, hash));
}
// document addr relay under load
// document peer handshake validation
// tidy chain reorg walk
// fix key pool refill on 32-bit builds
// refactor Base58Check round trip
// tidy wallet key encryption
// clean up script cache on shutdown
// reorder key pool refill for older peers
// drop CBlockLocator serialization
