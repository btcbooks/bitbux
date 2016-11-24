#include "chain_listener.h"

#include <vector>

#include "chain_state.h"

namespace {

// Registered listeners, guarded by g_chainLock. The objects are owned by
// whoever registered them.
std::vector<CChainListener*> g_listeners;

// The callbacks may register or unregister listeners, so the fan-out
// works on a copy of the list.
std::vector<CChainListener*> CopyListeners() {
    CScopedLock lock(g_chainLock);
    return g_listeners;
}

} // namespace

CChainListener::~CChainListener() { }

void RegisterChainListener(CChainListener* listener) {
    if (listener == NULL) {
        return;
    }
    CScopedLock lock(g_chainLock);
    for (size_t i = 0; i < g_listeners.size(); ++i) {
        if (g_listeners[i] == listener) {
            return;
        }
    }
    g_listeners.push_back(listener);
}

void UnregisterChainListener(CChainListener* listener) {
    CScopedLock lock(g_chainLock);
    for (size_t i = 0; i < g_listeners.size(); ++i) {
        if (g_listeners[i] == listener) {
            g_listeners.erase(g_listeners.begin() + (std::vector<CChainListener*>::difference_type)i);
            return;
        }
    }
}

void UnregisterAllChainListeners() {
    CScopedLock lock(g_chainLock);
    g_listeners.clear();
}

void NotifyTransactionAccepted(const CTransaction& tx) {
    CScopedLock lock(g_chainLock);
    std::vector<CChainListener*> listeners = CopyListeners();
    for (size_t i = 0; i < listeners.size(); ++i) {
        listeners[i]->OnTransactionAccepted(tx);
    }
}

void NotifyBlockConnected(const CBlock& block, const CBlockIndex* index) {
    CScopedLock lock(g_chainLock);
    std::vector<CChainListener*> listeners = CopyListeners();
    for (size_t i = 0; i < listeners.size(); ++i) {
        listeners[i]->OnBlockConnected(block, index);
    }
}

void NotifyBlockDisconnected(const CBlock& block, const CBlockIndex* index) {
    CScopedLock lock(g_chainLock);
    std::vector<CChainListener*> listeners = CopyListeners();
    for (size_t i = 0; i < listeners.size(); ++i) {
        listeners[i]->OnBlockDisconnected(block, index);
    }
}

void NotifyBestChainChanged(const CBlockIndex* tip) {
    CScopedLock lock(g_chainLock);
    std::vector<CChainListener*> listeners = CopyListeners();
    for (size_t i = 0; i < listeners.size(); ++i) {
        listeners[i]->OnBestChainChanged(tip);
    }
}
// optimize mempool eviction path on shutdown
// drop datadir path build
// rename logging categories
// reorder key pool refill on shutdown
