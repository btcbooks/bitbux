#include "miner_worker.h"

#include <string>

#include <pthread.h>

#include "util_log.h"
#include "util_signal.h"
#include "util_sync.h"
#include "util_time.h"
#include "pow_template.h"
#include "chain_block_index.h"
#include "chain_state.h"
#include "miner_coinbase.h"
#include "miner_submit.h"
#include "miner_template.h"

namespace {

// Length of the period over which the hash rate is measured, and the age
// after which a measurement no longer describes running work.
const long long MINER_RATE_PERIOD_MS = 4000;
const long long MINER_RATE_STALE_MS = 3 * MINER_RATE_PERIOD_MS;
const double MILLIS_PER_SECOND = 1000.0;

// Pause after a failed attempt to build a template.
const int MINER_RETRY_SLEEP_MS = 200;
const int MINER_RETRY_SLEEPS = 5;

// Hashes a generation thread tries before it looks at the tip again.
const uint64 MINER_SLICE_TRIES = (uint64)MINER_SCAN_BATCH * 16;

// Each generation thread starts its extra nonce in its own range so that
// the threads never search the same headers.
const unsigned int MINER_THREAD_NONCE_SHIFT = 24;

const uint64 NONCE_SPACE = ((uint64)1) << 32;
const long long MILLIS_PER_SECOND_INT = 1000;
const long long MILLIS_PER_REFRESH =
    (long long)MINER_TEMPLATE_REFRESH_SEC * MILLIS_PER_SECOND_INT;

class CMinerThreadArg {
public:
    int m_index;
    CScript m_payTo;

    CMinerThreadArg();
};

CMinerThreadArg::CMinerThreadArg() : m_index(0), m_payTo()
{
}

CCriticalSection g_minerLock;
std::vector<pthread_t> g_minerThreads;
CMinerThreadArg g_minerArgs[MINER_MAX_THREADS];
volatile bool g_minerStop = false;
bool g_minerRunning = false;

CCriticalSection g_rateLock;
uint64 g_rateHashes = 0;
long long g_rateStart = 0;
long long g_rateUpdated = 0;
double g_hashRate = 0.0;

void CountHashes(uint64 count)
{
    CScopedLock lock(g_rateLock);
    long long now = GetTimeMillis();
    if (g_rateStart == 0) {
        g_rateStart = now;
    }
    g_rateHashes += count;
    long long elapsed = now - g_rateStart;
    if (elapsed >= MINER_RATE_PERIOD_MS) {
        g_hashRate = (double)g_rateHashes * MILLIS_PER_SECOND / (double)elapsed;
        g_rateHashes = 0;
        g_rateStart = now;
        g_rateUpdated = now;
    }
}

bool StopRequested(const volatile bool* stop)
{
    return ShutdownRequested() || (stop != NULL && *stop);
}

// True while the block still extends the tip of the best chain.
bool TemplateIsCurrent(const CBlock& block)
{
    CScopedLock lock(g_chainLock);
    CBlockIndex* tip = ChainTip();
    return tip != NULL && tip->m_hash == block.m_header.m_hashPrev;
}

void PauseAfterFailure()
{
    for (int i = 0; i < MINER_RETRY_SLEEPS && !StopRequested(&g_minerStop); ++i) {
        SleepMillis(MINER_RETRY_SLEEP_MS);
    }
}

void* MinerThreadEntry(void* arg)
{
    CMinerThreadArg* self = (CMinerThreadArg*)arg;
    LogPrintf("miner: generation thread %d started", self->m_index);

    while (!StopRequested(&g_minerStop)) {
        CBlock block;
        int64 fees = 0;
        unsigned int firstExtraNonce = ((unsigned int)self->m_index) << MINER_THREAD_NONCE_SHIFT;
        if (!CreateBlockTemplate(self->m_payTo, block, &fees) ||
            !SetExtraNonce(block, firstExtraNonce)) {
            PauseAfterFailure();
            continue;
        }

        // Search in slices; between slices give up the template when the
        // tip moved or the template became old.
        long long started = GetTimeMillis();
        bool found = false;
        while (!StopRequested(&g_minerStop)) {
            if (MineBlock(block, MINER_SLICE_TRIES, &g_minerStop)) {
                found = true;
                break;
            }
            if (!TemplateIsCurrent(block) || GetTimeMillis() - started >= MILLIS_PER_REFRESH) {
                break;
            }
        }
        if (!found) {
            continue;
        }

        std::string reason;
        if (SubmitBlock(block, &reason)) {
            LogPrintf("miner: thread %d generated block %s", self->m_index,
                      block.GetHash().GetHex().c_str());
        } else {
            LogPrintf("miner: thread %d found a block that was not accepted: %s",
                      self->m_index, reason.c_str());
        }
    }

    LogPrintf("miner: generation thread %d stopped", self->m_index);
    return NULL;
}

}

bool MineBlock(CBlock& block, uint64 maxTries, const volatile bool* stop)
{
    if (block.m_vtx.empty()) {
        return LogError("miner: cannot search a block without a coinbase");
    }
    CPowTemplate work;
    if (!work.Assign(block.m_header)) {
        return LogError("miner: target bits %08x of the block do not decode",
                        block.m_header.m_bits);
    }

    // The search resumes at the nonce stored in the header, and when it
    // gives up it leaves the next untried nonce there, so that a caller
    // may continue the same block later.
    uint64 next = block.m_header.m_nonce;
    uint64 tried = 0;
    while (!StopRequested(stop) && (maxTries == 0 || tried < maxTries)) {
        uint64 count = MINER_SCAN_BATCH;
        if (count > NONCE_SPACE - next) {
            count = NONCE_SPACE - next;
        }
        if (maxTries != 0 && count > maxTries - tried) {
            count = maxTries - tried;
        }

        uint32 nonce = 0;
        uint256 hash;
        bool found = work.Scan((uint32)next, (uint32)count, &nonce, &hash);
        CountHashes(count);
        if (found) {
            block.m_header.m_nonce = nonce;
            return true;
        }
        tried += count;
        next += count;

        if (next >= NONCE_SPACE) {
            // Every nonce failed for this header: change the coinbase,
            // which changes the Merkle root, and start over.
            if (!BumpExtraNonce(block)) {
                return false;
            }
            long long now = GetAdjustedTime();
            if (now > (long long)block.m_header.m_time) {
                block.m_header.m_time = (uint32)now;
            }
            block.m_header.m_nonce = 0;
            next = 0;
            if (!work.Assign(block.m_header)) {
                return LogError("miner: target bits %08x of the block do not decode",
                                block.m_header.m_bits);
            }
        }
    }

    block.m_header.m_nonce = (uint32)next;
    return false;
}

bool GenerateBlocks(int count, const CScript& payTo, std::vector<uint256>& hashes)
{
    hashes.clear();
    if (count <= 0) {
        return LogError("miner: block count %d is not positive", count);
    }
    for (int i = 0; i < count; ++i) {
        if (ShutdownRequested()) {
            return LogError("miner: generation interrupted by shutdown after %d blocks", i);
        }
        CBlock block;
        int64 fees = 0;
        if (!CreateBlockTemplate(payTo, block, &fees)) {
            return LogError("miner: no template for block %d of %d", i + 1, count);
        }
        if (!MineBlock(block, 0, NULL)) {
            return LogError("miner: search for block %d of %d was interrupted", i + 1, count);
        }
        std::string reason;
        if (!SubmitBlock(block, &reason)) {
            return LogError("miner: block %d of %d was not accepted: %s", i + 1, count,
                            reason.c_str());
        }
        hashes.push_back(block.GetHash());
    }
    return true;
}

bool MinerStart(int threads, const CScript& payTo)
{
    CScopedLock lock(g_minerLock);
    if (g_minerRunning) {
        return LogError("miner: generation is already running");
    }
    if (threads < 1 || threads > MINER_MAX_THREADS) {
        return LogError("miner: thread count %d is outside 1 to %d", threads, MINER_MAX_THREADS);
    }
    if (payTo.Empty()) {
        return LogError("miner: generation needs a payout script");
    }

    g_minerStop = false;
    g_minerThreads.clear();
    for (int i = 0; i < threads; ++i) {
        g_minerArgs[i].m_index = i;
        g_minerArgs[i].m_payTo = payTo;
        pthread_t handle;
        if (!ThreadStart(MinerThreadEntry, &g_minerArgs[i], &handle)) {
            LogError("miner: cannot start generation thread %d", i);
            break;
        }
        g_minerThreads.push_back(handle);
    }

    if (g_minerThreads.size() != (size_t)threads) {
        // Roll back the threads that did start.
        g_minerStop = true;
        for (size_t i = 0; i < g_minerThreads.size(); ++i) {
            ThreadJoin(g_minerThreads[i]);
        }
        g_minerThreads.clear();
        return false;
    }

    g_minerRunning = true;
    LogPrintf("miner: generation started with %d threads", threads);
    return true;
}

void MinerStop()
{
    CScopedLock lock(g_minerLock);
    if (!g_minerRunning) {
        return;
    }
    g_minerStop = true;
    for (size_t i = 0; i < g_minerThreads.size(); ++i) {
        ThreadJoin(g_minerThreads[i]);
    }
    g_minerThreads.clear();
    g_minerRunning = false;
    LogPrintf("miner: generation stopped");
}

bool MinerRunning()
{
    CScopedLock lock(g_minerLock);
    return g_minerRunning;
}

int MinerThreadCount()
{
    CScopedLock lock(g_minerLock);
    return (int)g_minerThreads.size();
}

double MinerHashRate()
{
    CScopedLock lock(g_rateLock);
    if (g_rateUpdated == 0 || GetTimeMillis() - g_rateUpdated > MINER_RATE_STALE_MS) {
        return 0.0;
    }
    return g_hashRate;
}
// drop merkle branch build
// trim block index lookup
// clean up orphan block handling in the RPC path
// rename shutdown sequence
// tidy descriptor parse on shutdown
