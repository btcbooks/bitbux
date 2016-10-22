#include "harness.h"

#include <string>
#include <vector>

#include "core_amount.h"
#include "core_chain_params.h"
#include "core_types.h"
#include "core_uint256.h"
#include "util_path.h"
#include "util_signal.h"
#include "script_script.h"
#include "script_standard.h"
#include "block_block.h"
#include "block_store.h"
#include "pow_check.h"
#include "db_env.h"
#include "chain_block_index.h"
#include "chain_state.h"
#include "miner_coinbase.h"
#include "miner_submit.h"
#include "miner_template.h"
#include "miner_worker.h"

namespace {

// Brings up an empty regression-network ledger in a scratch directory.
bool StartLedger(const char* tag, std::string& dir)
{
    ResetShutdown();
    SelectParams(NETWORK_REGNET);
    dir = TestTempDir(tag);
    SetDataDir(dir);
    ResetBlockStore();
    if (!GetDbEnv().Open(dir)) {
        return false;
    }
    std::string error;
    return InitChain(&error);
}

void StopLedger(const std::string& dir)
{
    ShutdownChain();
    GetDbEnv().Close();
    ResetBlockStore();
    TestRemoveDir(dir);
    SelectParams(NETWORK_MAIN);
}

CScript TestPayTo()
{
    uint160 keyId;
    keyId.begin()[0] = 0x5a;
    keyId.begin()[19] = 0x01;
    return MakePayToKeyHash(keyId);
}

uint256 TipHash()
{
    CScopedLock lock(g_chainLock);
    CBlockIndex* tip = ChainTip();
    return tip == NULL ? uint256() : tip->m_hash;
}

}

BB_TEST(miner_generate_template_on_fresh_ledger)
{
    std::string dir;
    bool started = StartLedger("miner_template", dir);
    BB_CHECK(started);
    if (started) {
        BB_CHECK(ChainHeight() == 0);
        CScript payTo = TestPayTo();
        CBlock block;
        int64 fees = -1;
        BB_CHECK(CreateBlockTemplate(payTo, block, &fees));
        BB_CHECK(fees == 0);
        BB_CHECK(block.m_vtx.size() == 1);
        BB_CHECK(block.m_header.m_version == BLOCK_CURRENT_VERSION);
        BB_CHECK(block.m_header.m_hashPrev == TipHash());
        BB_CHECK(block.m_header.m_bits == Params().m_powLimitBits);
        BB_CHECK(block.m_header.m_nonce == 0);
        BB_CHECK(block.m_header.m_time > Params().m_genesisTime);
        BB_CHECK(block.m_header.m_merkleRoot == block.BuildMerkleRoot());
        if (block.m_vtx.size() == 1) {
            const CTransaction& coinbase = block.m_vtx[0];
            BB_CHECK(coinbase.IsCoinBase());
            BB_CHECK(coinbase.GetValueOut() == GetBlockSubsidy(1, Params()));
            BB_CHECK(coinbase.m_vout.size() == 1);
            BB_CHECK(coinbase.m_vout[0].m_scriptPubKey == payTo);
            int height = 0;
            BB_CHECK(GetCoinbaseHeight(coinbase, &height));
            BB_CHECK(height == 1);
            unsigned int extraNonce = 1;
            BB_CHECK(GetCoinbaseExtraNonce(coinbase, &extraNonce));
            BB_CHECK(extraNonce == 0);
        }
    }
    StopLedger(dir);
}

BB_TEST(miner_generate_mine_and_submit)
{
    std::string dir;
    bool started = StartLedger("miner_submit", dir);
    BB_CHECK(started);
    if (started) {
        unsigned int acceptedBefore = MinerBlocksAccepted();
        unsigned int rejectedBefore = MinerBlocksRejected();
        int64 feesBefore = MinerFeesCollected();

        CBlock block;
        int64 fees = 0;
        BB_CHECK(CreateBlockTemplate(TestPayTo(), block, &fees));

        // A stop flag that is already set ends the search before the first
        // batch and leaves the block untouched.
        volatile bool stop = true;
        BB_CHECK(!MineBlock(block, 0, &stop));
        BB_CHECK(block.m_header.m_nonce == 0);

        BB_CHECK(MineBlock(block, 0, NULL));
        BB_CHECK(CheckProofOfWork(block.GetHash(), block.m_header.m_bits, Params()));

        std::string reason;
        BB_CHECK(SubmitBlock(block, &reason));
        BB_CHECK(ChainHeight() == 1);
        BB_CHECK(TipHash() == block.GetHash());
        BB_CHECK(MinerBlocksAccepted() == acceptedBefore + 1);
        BB_CHECK(MinerBlocksRejected() == rejectedBefore);
        BB_CHECK(MinerFeesCollected() == feesBefore);

        // The same block again no longer extends the tip.
        reason.clear();
        BB_CHECK(!SubmitBlock(block, &reason));
        BB_CHECK(!reason.empty());
        BB_CHECK(ChainHeight() == 1);
        BB_CHECK(MinerBlocksRejected() == rejectedBefore + 1);
    }
    StopLedger(dir);
}

BB_TEST(miner_generate_blocks_raise_height)
{
    std::string dir;
    bool started = StartLedger("miner_generate", dir);
    BB_CHECK(started);
    if (started) {
        std::vector<uint256> hashes;
        BB_CHECK(GenerateBlocks(3, TestPayTo(), hashes));
        BB_CHECK(hashes.size() == 3);
        BB_CHECK(ChainHeight() == 3);
        if (hashes.size() == 3) {
            BB_CHECK(hashes[0] != hashes[1]);
            BB_CHECK(hashes[1] != hashes[2]);
            BB_CHECK(TipHash() == hashes[2]);
            CScopedLock lock(g_chainLock);
            CBlockIndex* first = ChainAt(1);
            BB_CHECK(first != NULL && first->m_hash == hashes[0]);
        }

        // A count that is not positive is refused and changes nothing.
        std::vector<uint256> none;
        BB_CHECK(!GenerateBlocks(0, TestPayTo(), none));
        BB_CHECK(!GenerateBlocks(-1, TestPayTo(), none));
        BB_CHECK(none.empty());
        BB_CHECK(ChainHeight() == 3);
    }
    StopLedger(dir);
}

BB_TEST(miner_generate_stale_block_rejected)
{
    std::string dir;
    bool started = StartLedger("miner_stale", dir);
    BB_CHECK(started);
    if (started) {
        // A template built on the first block, mined only after the chain
        // has moved on.
        CBlock late;
        int64 fees = 0;
        BB_CHECK(CreateBlockTemplate(TestPayTo(), late, &fees));

        std::vector<uint256> hashes;
        BB_CHECK(GenerateBlocks(1, TestPayTo(), hashes));
        BB_CHECK(ChainHeight() == 1);

        BB_CHECK(MineBlock(late, 0, NULL));
        unsigned int rejectedBefore = MinerBlocksRejected();
        std::string reason;
        BB_CHECK(!SubmitBlock(late, &reason));
        BB_CHECK(!reason.empty());
        BB_CHECK(ChainHeight() == 1);
        BB_CHECK(MinerBlocksRejected() == rejectedBefore + 1);
        if (hashes.size() == 1) {
            BB_CHECK(TipHash() == hashes[0]);
        }
    }
    StopLedger(dir);
}

BB_TEST(miner_generate_background_start_stop)
{
    BB_CHECK(!MinerRunning());
    BB_CHECK(MinerThreadCount() == 0);
    // Out of range thread counts and an empty payout script are refused.
    BB_CHECK(!MinerStart(0, TestPayTo()));
    BB_CHECK(!MinerStart(MINER_MAX_THREADS + 1, TestPayTo()));
    BB_CHECK(!MinerStart(1, CScript()));
    BB_CHECK(!MinerRunning());
    // Stopping while stopped does nothing.
    MinerStop();
    BB_CHECK(!MinerRunning());
}
// guard txmempool trim
// trim Base58Check round trip
// document orphan block handling
// guard lock ordering in net in the RPC path
// reorder CBlockLocator serialization
