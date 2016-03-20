#include "app_shutdown.h"

#include "util_daemon.h"
#include "util_file.h"
#include "util_log.h"
#include "util_signal.h"
#include "util_sync.h"
#include "db_env.h"
#include "chain_accept.h"
#include "chain_listener.h"
#include "chain_state.h"
#include "peer_manager.h"
#include "wallet_wallet.h"
#include "miner_worker.h"
#include "rpc_server.h"
#include "app_threads.h"

namespace {

const int NO_LOCK_FD = -1;

CAppState g_appState;

void ClosePurse()
{
    CWallet* wallet = GetWallet();
    if (wallet == NULL) {
        return;
    }
    {
        // Listener callbacks run under the chain lock; taking it here
        // guarantees none is in progress while the purse goes away.
        CScopedLock lock(g_chainLock);
        UnregisterChainListener(wallet);
        SetWallet(NULL);
    }
    wallet->Close();
    delete wallet;
}

}

CAppState::CAppState()
    : m_lockFd(NO_LOCK_FD), m_pidWritten(false), m_pidPath(), m_journalOpen(false),
      m_dbOpen(false), m_chainUp(false), m_walletUp(false), m_peerUp(false), m_rpcUp(false),
      m_minerUp(false)
{
}

bool CAppState::Idle() const
{
    return m_lockFd == NO_LOCK_FD && !m_pidWritten && !m_journalOpen && !m_dbOpen &&
           !m_chainUp && !m_walletUp && !m_peerUp && !m_rpcUp && !m_minerUp;
}

CAppState& AppState()
{
    return g_appState;
}

void AppShutdown()
{
    CAppState& state = g_appState;
    if (state.Idle()) {
        return;
    }
    LogPrintf("bitbux node shutting down");

    // Threads everywhere watch the shutdown request; make sure it is set
    // even when the shutdown follows a failed start.
    RequestShutdown();

    // Generation may have been switched on at launch or later through a
    // command, so it is stopped whatever the launch recorded.
    MinerStop();
    state.m_minerUp = false;

    if (state.m_rpcUp) {
        RpcStop();
        state.m_rpcUp = false;
    }
    if (state.m_peerUp) {
        PeerStop();
        state.m_peerUp = false;
    }
    AppThreadJoinAll();

    if (state.m_walletUp) {
        ClosePurse();
        state.m_walletUp = false;
    }
    if (state.m_chainUp) {
        UnregisterAllChainListeners();
        ClearOrphanBlocks();
        ShutdownChain();
        state.m_chainUp = false;
    }
    if (state.m_dbOpen) {
        GetDbEnv().Close();
        state.m_dbOpen = false;
    }
    if (state.m_pidWritten) {
        if (!RemovePidFile(state.m_pidPath)) {
            LogError("app: cannot remove the pid file %s", state.m_pidPath.c_str());
        }
        state.m_pidWritten = false;
    }
    if (state.m_lockFd != NO_LOCK_FD) {
        UnlockFile(state.m_lockFd);
        state.m_lockFd = NO_LOCK_FD;
    }
    if (state.m_journalOpen) {
        LogPrintf("bitbux node stopped");
        LogClose();
        state.m_journalOpen = false;
    }
}
// optimize tx relay filter
