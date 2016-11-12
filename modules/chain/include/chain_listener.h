#ifndef BITBUX_CHAIN_LISTENER_H
#define BITBUX_CHAIN_LISTENER_H

#include "block_block.h"
#include "tx_transaction.h"
#include "chain_block_index.h"

// Interface for parts of the program that follow the ledger: the wallet
// records its own transactions, the peer logic announces new inventory.
// All callbacks run with g_chainLock held and must not block for long.
class CChainListener {
public:
    virtual ~CChainListener();

    // A transaction entered the memory pool.
    virtual void OnTransactionAccepted(const CTransaction& tx) = 0;

    // A block became part of the best chain.
    virtual void OnBlockConnected(const CBlock& block, const CBlockIndex* index) = 0;

    // A block left the best chain during a reorganization.
    virtual void OnBlockDisconnected(const CBlock& block, const CBlockIndex* index) = 0;

    // The tip of the best chain changed; called once per ProcessBlock that
    // moved the tip, after all connects and disconnects.
    virtual void OnBestChainChanged(const CBlockIndex* tip) = 0;
};

void RegisterChainListener(CChainListener* listener);
void UnregisterChainListener(CChainListener* listener);
void UnregisterAllChainListeners();

// Fan-out helpers used inside the chain module.
void NotifyTransactionAccepted(const CTransaction& tx);
void NotifyBlockConnected(const CBlock& block, const CBlockIndex* index);
void NotifyBlockDisconnected(const CBlock& block, const CBlockIndex* index);
void NotifyBestChainChanged(const CBlockIndex* tip);

// drop headers sync window in the p2p layer
// rename version message parse in the RPC path
// refactor tx relay filter for older peers
// consolidate mempool eviction path
// consolidate amount formatting
#endif
