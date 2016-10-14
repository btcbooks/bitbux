#include "chain_reorg.h"

#include <set>
#include <vector>

#include "util_log.h"
#include "block_block.h"
#include "chain_connect.h"
#include "chain_listener.h"
#include "chain_locator.h"
#include "chain_mempool.h"
#include "chain_state.h"

namespace {

void SetReason(std::string* reason, const std::string& text) {
    if (reason != NULL) {
        *reason = text;
    }
}

// Applies the planned disconnects and connects to the view. The blocks
// read on the way are kept for the pool update and the notifications.
bool ApplyBranchChange(const std::vector<CBlockIndex*>& toDisconnect,
                       const std::vector<CBlockIndex*>& toConnect,
                       CTxIndexView& view,
                       std::vector<CBlock>& disconnected,
                       std::vector<CBlock>& connected,
                       bool* invalid, std::string* reason) {
    for (size_t i = 0; i < toDisconnect.size(); ++i) {
        CBlock block;
        if (!ReadBlock(toDisconnect[i], block)) {
            SetReason(reason, "a block of the current chain could not be read from the ledger");
            return false;
        }
        if (!DisconnectBlock(block, toDisconnect[i], view, reason)) {
            return false;
        }
        disconnected.push_back(block);
    }

    for (size_t i = 0; i < toConnect.size(); ++i) {
        CBlock block;
        if (!ReadBlock(toConnect[i], block)) {
            SetReason(reason, "a block of the new branch could not be read from the ledger");
            return false;
        }
        int64 fees = 0;
        int rc = ConnectBlock(block, toConnect[i], view, &fees, reason);
        if (rc == CONNECT_INVALID) {
            // Remember the offender so that its branch is not tried again.
            MarkBlockInvalid(toConnect[i]->m_hash);
            *invalid = true;
            return false;
        }
        if (rc != CONNECT_OK) {
            return false;
        }
        connected.push_back(block);
    }
    return true;
}

// Brings the memory pool in line with the new best chain.
void UpdatePoolAfterChange(const std::vector<CBlock>& disconnected,
                           const std::vector<CBlock>& connected) {
    // What a block confirmed leaves the pool, together with everything
    // that spends the same outputs differently.
    for (size_t b = 0; b < connected.size(); ++b) {
        const CBlock& block = connected[b];
        for (size_t i = 0; i < block.m_vtx.size(); ++i) {
            MempoolRemove(block.m_vtx[i].GetHash(), false);
            MempoolRemoveConflicts(block.m_vtx[i]);
        }
    }

    // Transactions of the abandoned blocks go back to the pool when they
    // are still valid on the new chain. The blocks were collected from the
    // tip down, so the oldest one, whose transactions the later ones may
    // depend on, is handled first.
    for (size_t b = disconnected.size(); b > 0; --b) {
        const CBlock& block = disconnected[b - 1];
        for (size_t i = 0; i < block.m_vtx.size(); ++i) {
            const CTransaction& tx = block.m_vtx[i];
            bool kept = false;
            if (!tx.IsCoinBase()) {
                std::string why;
                kept = AcceptToMemoryPool(tx, NULL, &why);
                if (!kept) {
                    LogDebug("chain", "transaction %s of an abandoned block not returned to the pool: %s",
                             tx.GetHash().GetHex().c_str(), why.c_str());
                }
            }
            // Pool transactions that spend an output which no longer
            // exists anywhere have lost their footing.
            if (!kept && !MempoolContains(tx.GetHash())) {
                CTransaction confirmedCopy;
                int height = -1;
                if (!FindTransaction(tx.GetHash(), confirmedCopy, &height)) {
                    MempoolRemoveDependents(tx);
                }
            }
        }
    }
}

} // namespace

bool HasInvalidAncestor(const CBlockIndex* index) {
    CScopedLock lock(g_chainLock);
    // Blocks on the best chain were connected, so they are valid; the
    // walk stops there.
    const CBlockIndex* walk = index;
    while (walk != NULL && !IsInBestChain(walk)) {
        if (IsBlockMarkedInvalid(walk->m_hash)) {
            return true;
        }
        walk = walk->m_prev;
    }
    return false;
}

bool SetBestChain(CBlockIndex* newTip, bool* invalid, std::string* reason) {
    CScopedLock lock(g_chainLock);
    bool unusedInvalid = false;
    if (invalid == NULL) {
        invalid = &unusedInvalid;
    }
    *invalid = false;

    if (newTip == NULL) {
        SetReason(reason, "no block given");
        return LogError("SetBestChain: called without a block");
    }
    CChain& chain = GetBestChain();
    CBlockIndex* oldTip = chain.Tip();
    if (newTip == oldTip) {
        return true;
    }
    if (HasInvalidAncestor(newTip)) {
        SetReason(reason, "the branch contains an invalid block");
        *invalid = true;
        return false;
    }

    // Plan: everything above the fork leaves the chain, tip first; the new
    // branch is connected from the fork upwards.
    const CBlockIndex* fork = NULL;
    if (oldTip != NULL) {
        fork = FindCommonAncestor(oldTip, newTip);
        if (fork == NULL) {
            SetReason(reason, "the block is not connected to the current chain");
            return LogError("SetBestChain: block %s shares no ancestor with the best chain",
                            newTip->m_hash.GetHex().c_str());
        }
    }
    std::vector<CBlockIndex*> toDisconnect;
    for (CBlockIndex* walk = oldTip; walk != NULL && walk != fork; walk = walk->m_prev) {
        toDisconnect.push_back(walk);
    }
    std::vector<CBlockIndex*> branch;
    for (CBlockIndex* walk = newTip; walk != NULL && walk != fork; walk = walk->m_prev) {
        branch.push_back(walk);
    }
    std::vector<CBlockIndex*> toConnect(branch.rbegin(), branch.rend());

    if (!toDisconnect.empty()) {
        LogPrintf("reorganizing: leaving %u blocks above height %d, connecting %u",
                  (unsigned int)toDisconnect.size(), fork != NULL ? fork->m_height : -1,
                  (unsigned int)toConnect.size());
    }

    // The index changes and the new tip are committed together, so a
    // failure at any point leaves the stored state as it was.
    CTxDb& txDb = GetTxDb();
    if (!txDb.TxnBegin()) {
        SetReason(reason, "cannot start a database transaction");
        return LogError("SetBestChain: cannot start a database transaction");
    }

    CTxIndexView view(&txDb);
    std::vector<CBlock> disconnected;
    std::vector<CBlock> connected;
    bool ok = ApplyBranchChange(toDisconnect, toConnect, view, disconnected, connected,
                                invalid, reason);
    if (ok && !view.Flush()) {
        SetReason(reason, "cannot write the transaction index");
        ok = false;
    }
    if (ok && !txDb.WriteBestChain(newTip->m_hash)) {
        SetReason(reason, "cannot record the new best chain");
        LogError("SetBestChain: cannot record block %s as the best chain",
                 newTip->m_hash.GetHex().c_str());
        ok = false;
    }
    if (!ok) {
        if (!txDb.TxnAbort()) {
            LogError("SetBestChain: cannot abort the database transaction");
        }
        return false;
    }
    if (!txDb.TxnCommit()) {
        SetReason(reason, "cannot commit the database transaction");
        return LogError("SetBestChain: cannot commit the change to block %s",
                        newTip->m_hash.GetHex().c_str());
    }

    // The stored state has changed; now the memory follows.
    chain.SetTip(newTip);
    UpdatePoolAfterChange(disconnected, connected);

    for (size_t i = 0; i < disconnected.size(); ++i) {
        NotifyBlockDisconnected(disconnected[i], toDisconnect[i]);
    }
    for (size_t i = 0; i < connected.size(); ++i) {
        NotifyBlockConnected(connected[i], toConnect[i]);
    }

    LogPrintf("new best chain: height %d, block %s, work %s", newTip->m_height,
              newTip->m_hash.GetHex().c_str(), newTip->m_chainWork.GetHex().c_str());
    return true;
}

bool ActivateBestChain() {
    CScopedLock lock(g_chainLock);
    // Candidates that failed in this call; a failed candidate marks a
    // block invalid, this set only guards against trying one twice.
    std::set<const CBlockIndex*> tried;

    for (;;) {
        const CBlockIndex* tip = ChainTip();
        std::vector<CBlockIndex*> all;
        GetAllBlockIndexes(all);

        CBlockIndex* best = NULL;
        for (size_t i = 0; i < all.size(); ++i) {
            CBlockIndex* candidate = all[i];
            if (tip != NULL && !(candidate->m_chainWork > tip->m_chainWork)) {
                continue;
            }
            if (best != NULL && !(candidate->m_chainWork > best->m_chainWork)) {
                continue;
            }
            if (tried.count(candidate) != 0 || HasInvalidAncestor(candidate)) {
                continue;
            }
            best = candidate;
        }
        if (best == NULL) {
            return true;
        }

        bool invalid = false;
        std::string why;
        if (SetBestChain(best, &invalid, &why)) {
            NotifyBestChainChanged(best);
            continue;
        }
        if (!invalid) {
            return LogError("ActivateBestChain: cannot switch to block %s: %s",
                            best->m_hash.GetHex().c_str(), why.c_str());
        }
        LogPrintf("branch ending at block %s is invalid: %s",
                  best->m_hash.GetHex().c_str(), why.c_str());
        tried.insert(best);
    }
}
// guard OpenSSL RAND seeding
// split OpenSSL RAND seeding under load
// reorder ban score accounting
// harden headers sync window
// clarify Base58Check round trip
// simplify script cache
// clarify OpenSSL RAND seeding on shutdown
// fix mempool eviction path on shutdown
