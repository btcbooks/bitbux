#include "chain_accept.h"

#include <deque>
#include <vector>

#include "core_chain_params.h"
#include "util_log.h"
#include "util_time.h"
#include "block_check.h"
#include "block_store.h"
#include "chain_contextual.h"
#include "chain_listener.h"
#include "chain_orphans.h"
#include "chain_reorg.h"
#include "chain_state.h"

namespace {

void SetReason(std::string* reason, const std::string& text) {
    if (reason != NULL) {
        *reason = text;
    }
}

// Stores a block whose parent is known and that already passed the
// context-free checks, links it into the tree and switches the best chain
// when its branch now has the most work. Returns a BLOCK_RESULT_* code.
int AcceptBlock(const CBlock& block, const uint256& hash, CBlockIndex* parent,
                std::string* reason) {
    if (HasInvalidAncestor(parent)) {
        SetReason(reason, "the block descends from an invalid block");
        return BLOCK_RESULT_INVALID;
    }
    if (!ContextualCheckBlock(block, parent, reason)) {
        return BLOCK_RESULT_INVALID;
    }

    int file = 0;
    uint32 pos = 0;
    if (!WriteBlockToDisk(block, &file, &pos)) {
        SetReason(reason, "the block could not be written to the ledger");
        LogError("AcceptBlock: cannot write block %s to the ledger", hash.GetHex().c_str());
        return BLOCK_RESULT_ERROR;
    }

    // The database record goes first: a node that exists only in memory
    // would be lost at the next start while its children are kept.
    CDiskBlockIndex disk;
    disk.m_hashPrev = block.m_header.m_hashPrev;
    disk.m_height = (int32)(parent->m_height + 1);
    disk.m_file = (int32)file;
    disk.m_blockPos = pos;
    disk.m_version = block.m_header.m_version;
    disk.m_merkleRoot = block.m_header.m_merkleRoot;
    disk.m_time = block.m_header.m_time;
    disk.m_bits = block.m_header.m_bits;
    disk.m_nonce = block.m_header.m_nonce;
    if (!GetBlockTreeDb().WriteBlockIndex(hash, disk)) {
        SetReason(reason, "the block could not be recorded in the block tree database");
        LogError("AcceptBlock: cannot record block %s in the block tree database",
                 hash.GetHex().c_str());
        return BLOCK_RESULT_ERROR;
    }

    CBlockIndex* index = AddBlockIndex(block.m_header, hash, file, pos);
    if (index == NULL) {
        SetReason(reason, "the block could not be linked into the block tree");
        return BLOCK_RESULT_ERROR;
    }

    // A branch replaces the best chain only when it has strictly more
    // work, so the block seen first wins a tie.
    const CBlockIndex* tip = ChainTip();
    if (tip == NULL || index->m_chainWork > tip->m_chainWork) {
        bool invalid = false;
        std::string why;
        if (!SetBestChain(index, &invalid, &why)) {
            SetReason(reason, why);
            if (invalid) {
                LogPrintf("block %s rejected while connecting: %s",
                          hash.GetHex().c_str(), why.c_str());
                return BLOCK_RESULT_INVALID;
            }
            LogError("AcceptBlock: cannot make block %s the best chain: %s",
                     hash.GetHex().c_str(), why.c_str());
            return BLOCK_RESULT_ERROR;
        }
    } else {
        LogPrintf("block %s stored on a side branch at height %d",
                  hash.GetHex().c_str(), index->m_height);
    }
    return BLOCK_RESULT_ACCEPTED;
}

// Accepts the orphans that were waiting for the given block, and in turn
// the orphans waiting for those.
void AcceptWaitingOrphans(const uint256& acceptedHash) {
    std::deque<uint256> queue;
    queue.push_back(acceptedHash);
    while (!queue.empty()) {
        uint256 parentHash = queue.front();
        queue.pop_front();

        std::vector<CBlock> children;
        TakeOrphanChildren(parentHash, children);
        if (children.empty()) {
            continue;
        }
        CBlockIndex* parent = LookupBlockIndex(parentHash);
        if (parent == NULL) {
            continue;
        }
        for (size_t i = 0; i < children.size(); ++i) {
            uint256 childHash = children[i].GetHash();
            if (LookupBlockIndex(childHash) != NULL) {
                continue;
            }
            std::string why;
            int rc = AcceptBlock(children[i], childHash, parent, &why);
            if (rc == BLOCK_RESULT_ACCEPTED) {
                queue.push_back(childHash);
            } else {
                LogPrintf("orphan block %s dropped: %s", childHash.GetHex().c_str(), why.c_str());
            }
        }
    }
}

} // namespace

bool ProcessBlock(const CBlock& block, int* result, std::string* reason) {
    CScopedLock lock(g_chainLock);
    int unused = BLOCK_RESULT_ERROR;
    if (result == NULL) {
        result = &unused;
    }
    *result = BLOCK_RESULT_ERROR;

    if (!ChainInitialized()) {
        SetReason(reason, "the ledger is not open");
        return false;
    }

    const uint256 hash = block.GetHash();
    if (IsBlockMarkedInvalid(hash)) {
        SetReason(reason, "the block was rejected before");
        *result = BLOCK_RESULT_INVALID;
        return false;
    }
    if (LookupBlockIndex(hash) != NULL || IsOrphanBlock(hash)) {
        SetReason(reason, "the block is already known");
        *result = BLOCK_RESULT_DUPLICATE;
        return false;
    }

    std::string why;
    if (!CheckBlock(block, Params(), (int64)GetAdjustedTime(), &why)) {
        SetReason(reason, why);
        LogPrintf("block %s rejected: %s", hash.GetHex().c_str(), why.c_str());
        *result = BLOCK_RESULT_INVALID;
        return false;
    }

    // Only the first block has no parent, and that one is always known.
    if (block.m_header.m_hashPrev.IsNull()) {
        SetReason(reason, "the block names no parent");
        *result = BLOCK_RESULT_INVALID;
        return false;
    }

    CBlockIndex* parent = LookupBlockIndex(block.m_header.m_hashPrev);
    if (parent == NULL) {
        AddOrphanBlock(block, hash);
        SetReason(reason, "the parent block is unknown");
        LogDebug("chain", "block %s kept as an orphan, parent %s is unknown",
                 hash.GetHex().c_str(), block.m_header.m_hashPrev.GetHex().c_str());
        *result = BLOCK_RESULT_ORPHAN;
        return false;
    }

    const CBlockIndex* tipBefore = ChainTip();
    *result = AcceptBlock(block, hash, parent, &why);
    if (*result == BLOCK_RESULT_ACCEPTED) {
        AcceptWaitingOrphans(hash);
    } else {
        SetReason(reason, why);
        if (*result == BLOCK_RESULT_INVALID) {
            LogPrintf("block %s rejected: %s", hash.GetHex().c_str(), why.c_str());
        }
    }

    // One notification for the whole call, however many blocks moved.
    const CBlockIndex* tipAfter = ChainTip();
    if (tipAfter != tipBefore) {
        NotifyBestChainChanged(tipAfter);
    }
    return *result == BLOCK_RESULT_ACCEPTED;
}
// fix addrman bucketing
// document OpenSSL RAND seeding in the p2p layer
// drop ban score accounting on shutdown
