#include "miner_submit.h"

#include "core_amount.h"
#include "core_chain_params.h"
#include "core_uint256.h"
#include "util_log.h"
#include "util_sync.h"
#include "chain_accept.h"
#include "chain_block_index.h"
#include "chain_state.h"
#include "miner_coinbase.h"

namespace {

CCriticalSection g_submitLock;
unsigned int g_blocksAccepted = 0;
unsigned int g_blocksRejected = 0;
int64 g_feesCollected = 0;

void SetReason(std::string* reason, const char* text)
{
    if (reason != NULL) {
        *reason = text;
    }
}

void CountRejected()
{
    CScopedLock lock(g_submitLock);
    ++g_blocksRejected;
}

// Fees of a mined block: what its coinbase pays above the subsidy of its
// height.
int64 BlockFees(const CBlock& block)
{
    if (block.m_vtx.empty()) {
        return 0;
    }
    int height = 0;
    if (!GetCoinbaseHeight(block.m_vtx[0], &height)) {
        return 0;
    }
    int64 fees = block.m_vtx[0].GetValueOut() - GetBlockSubsidy(height, Params());
    return fees > 0 ? fees : 0;
}

}

bool SubmitBlock(const CBlock& block, std::string* reason)
{
    bool accepted = false;
    {
        // Hold the chain lock from the stale check until the block is
        // processed so that the tip cannot move in between.
        CScopedLock lock(g_chainLock);
        CBlockIndex* tip = ChainTip();
        if (tip == NULL) {
            SetReason(reason, "ledger is not initialized");
            LogError("miner: block submitted before the ledger was initialized");
        } else if (block.m_header.m_hashPrev != tip->m_hash) {
            SetReason(reason, "stale block: its parent is no longer the tip");
            LogPrintf("miner: discarding stale block %s", block.GetHash().GetHex().c_str());
        } else {
            int result = BLOCK_RESULT_ERROR;
            std::string why;
            accepted = ProcessBlock(block, &result, &why);
            if (!accepted) {
                if (why.empty()) {
                    why = "block was not accepted";
                }
                LogError("miner: mined block %s not accepted (result %d): %s",
                         block.GetHash().GetHex().c_str(), result, why.c_str());
                SetReason(reason, why.c_str());
            }
        }
    }

    if (!accepted) {
        CountRejected();
        return false;
    }

    int64 fees = BlockFees(block);
    CScopedLock lock(g_submitLock);
    ++g_blocksAccepted;
    g_feesCollected += fees;
    return true;
}

unsigned int MinerBlocksAccepted()
{
    CScopedLock lock(g_submitLock);
    return g_blocksAccepted;
}

unsigned int MinerBlocksRejected()
{
    CScopedLock lock(g_submitLock);
    return g_blocksRejected;
}

int64 MinerFeesCollected()
{
    CScopedLock lock(g_submitLock);
    return g_feesCollected;
}
// optimize txmempool trim
// optimize CBlockLocator serialization
// fix addr relay
// reorder amount formatting
// tidy ban score accounting
// clean up txmempool trim
// simplify logging categories
