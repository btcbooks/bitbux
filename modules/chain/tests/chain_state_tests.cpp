#include "harness.h"

#include <string>
#include <vector>

#include "core_amount.h"
#include "core_block_locator.h"
#include "core_chain_params.h"
#include "core_limits.h"
#include "crypto_key.h"
#include "script_opcodes.h"
#include "pow_retarget.h"
#include "db_env.h"
#include "chain_accept.h"
#include "chain_locator.h"
#include "chain_mempool.h"
#include "chain_state.h"
#include "chain_test_util.h"

namespace {

// Published identity of the first block of each network.
const char* const EXPECTED_MERKLE_HEX =
    "c7965c558a42b30f974ca2a6a4af2c0119a89aeec1b1493b762dc7afc1f8f9de";
const char* const EXPECTED_MAIN_HASH_HEX =
    "00000842a4d7de31e4ed138b91a0031a73ed7b689f98668324f346f8efd06431";
const char* const EXPECTED_REGNET_HASH_HEX =
    "52f5d1bdd0ef60f5ecd9194438e9ff6505fed42a981e3f0db3779ef526981742";

// Length of the embedded text of the first block.
const size_t GENESIS_MESSAGE_LENGTH = 57;

// Blocks mined by the locator test: enough for the locator to start
// skipping heights.
const int LOCATOR_CHAIN_LENGTH = 15;

} // namespace

BB_TEST(chain_state_genesis_hash_main) {
    CBlock genesis = BuildGenesisBlock(ParamsFor(NETWORK_MAIN));
    BB_CHECK_EQUAL_STR(genesis.m_header.m_merkleRoot.GetHex(), EXPECTED_MERKLE_HEX);
    BB_CHECK_EQUAL_STR(genesis.GetHash().GetHex(), EXPECTED_MAIN_HASH_HEX);
    BB_CHECK_EQUAL_STR(genesis.GetHash().GetHex(), ParamsFor(NETWORK_MAIN).m_genesisHashHex);
}

BB_TEST(chain_state_genesis_hash_regnet) {
    CBlock genesis = BuildGenesisBlock(ParamsFor(NETWORK_REGNET));
    BB_CHECK_EQUAL_STR(genesis.m_header.m_merkleRoot.GetHex(), EXPECTED_MERKLE_HEX);
    BB_CHECK_EQUAL_STR(genesis.GetHash().GetHex(), EXPECTED_REGNET_HASH_HEX);
    BB_CHECK_EQUAL_STR(genesis.GetHash().GetHex(), ParamsFor(NETWORK_REGNET).m_genesisHashHex);
}

BB_TEST(chain_state_genesis_structure) {
    const CChainParams& params = ParamsFor(NETWORK_MAIN);
    CBlock genesis = BuildGenesisBlock(params);
    BB_CHECK(genesis.m_header.m_version == 1);
    BB_CHECK(genesis.m_header.m_hashPrev.IsNull());
    BB_CHECK(genesis.m_header.m_time == params.m_genesisTime);
    BB_CHECK(genesis.m_header.m_bits == params.m_genesisBits);
    BB_CHECK(genesis.m_header.m_nonce == params.m_genesisNonce);
    BB_CHECK(genesis.m_vtx.size() == 1);
    if (genesis.m_vtx.size() == 1) {
        const CTransaction& coinbase = genesis.m_vtx[0];
        BB_CHECK(coinbase.IsCoinBase());
        BB_CHECK(coinbase.m_version == 1);
        BB_CHECK(coinbase.m_lockTime == 0);
        BB_CHECK(coinbase.m_vin.size() == 1);
        BB_CHECK(coinbase.m_vin[0].m_sequence == SEQUENCE_FINAL);
        // One length byte in front of the text.
        BB_CHECK(coinbase.m_vin[0].m_scriptSig.Size() == GENESIS_MESSAGE_LENGTH + 1);
        BB_CHECK(coinbase.m_vout.size() == 1);
        BB_CHECK(coinbase.m_vout[0].m_value == params.m_initialSubsidy);
        BB_CHECK(coinbase.m_vout[0].m_scriptPubKey.Size() == 1);
        BB_CHECK(coinbase.m_vout[0].m_scriptPubKey.Bytes()[0] == OP_RETURN);
        BB_CHECK(genesis.m_header.m_merkleRoot == coinbase.GetHash());
    }
}

BB_TEST(chain_state_closed_ledger_answers) {
    BB_CHECK(!ChainInitialized());
    BB_CHECK(ChainTip() == NULL);
    BB_CHECK(ChainHeight() == -1);
    BB_CHECK(ChainAt(0) == NULL);
    BB_CHECK(GetDepthInBestChain(0) == 0);
    BB_CHECK(LookupBlockIndex(uint256((uint64)1)) == NULL);
    BB_CHECK(GetLocator(NULL).IsNull());
    BB_CHECK(FindFork(CBlockLocator()) == NULL);

    CBlock block = BuildGenesisBlock(ParamsFor(NETWORK_MAIN));
    int result = BLOCK_RESULT_ACCEPTED;
    std::string reason;
    BB_CHECK(!ProcessBlock(block, &result, &reason));
    BB_CHECK(result == BLOCK_RESULT_ERROR);
    BB_CHECK(!reason.empty());
}

BB_TEST(chain_state_init_creates_first_block) {
    std::string dir = ChainTestOpenLedger("chain_state_init");
    BB_CHECK(ChainInitialized());
    if (ChainInitialized()) {
        CBlockIndex* tip = ChainTip();
        BB_CHECK(tip != NULL);
        BB_CHECK(ChainHeight() == 0);
        BB_CHECK(BlockIndexCount() == 1);
        if (tip != NULL) {
            BB_CHECK_EQUAL_STR(tip->m_hash.GetHex(), EXPECTED_REGNET_HASH_HEX);
            BB_CHECK(tip->m_height == 0);
            BB_CHECK(tip->m_prev == NULL);
            BB_CHECK(tip->m_next == NULL);
            BB_CHECK(!tip->m_chainWork.IsZero());
            BB_CHECK(LookupBlockIndex(tip->m_hash) == tip);
            BB_CHECK(ChainAt(0) == tip);
            BB_CHECK(IsInBestChain(tip));

            CBlock stored;
            BB_CHECK(ReadBlock(tip, stored));
            BB_CHECK(stored.GetHash() == tip->m_hash);

            // The first coinbase is indexed like any other transaction.
            CBlock genesis = BuildGenesisBlock(Params());
            CTransaction found;
            int height = -1;
            BB_CHECK(FindTransaction(genesis.m_vtx[0].GetHash(), found, &height));
            BB_CHECK(height == 0);
            BB_CHECK(found == genesis.m_vtx[0]);

            BB_CHECK(GetNextWorkRequired(tip, Params()) == Params().m_powLimitBits);
        }
        BB_CHECK(ChainAt(1) == NULL);
        BB_CHECK(ChainAt(-1) == NULL);
        BB_CHECK(GetDepthInBestChain(0) == 1);
        BB_CHECK(GetDepthInBestChain(-1) == 0);
        BB_CHECK(GetDepthInBestChain(1) == 0);
        BB_CHECK(GetNextWorkRequired(NULL, Params()) == Params().m_genesisBits);
        // The regression network never reports catching up.
        BB_CHECK(!IsInitialBlockDownload());

        CTransaction none;
        int height = 0;
        BB_CHECK(!FindTransaction(uint256((uint64)5), none, &height));
        BB_CHECK(height == -1);

        // A second InitChain on an open ledger is harmless.
        std::string error;
        BB_CHECK(InitChain(&error));
        BB_CHECK(ChainHeight() == 0);
    }
    ChainTestCloseLedger(dir);
    BB_CHECK(!ChainInitialized());
    BB_CHECK(ChainTip() == NULL);
}

BB_TEST(chain_state_init_needs_open_environment) {
    // Without a database environment the ledger cannot be opened.
    BB_CHECK(!GetDbEnv().IsOpen());
    std::string error;
    BB_CHECK(!InitChain(&error));
    BB_CHECK(!error.empty());
    BB_CHECK(!ChainInitialized());
}

BB_TEST(chain_state_persists_across_restart) {
    std::string dir = ChainTestOpenLedger("chain_state_persist");
    BB_CHECK(ChainInitialized());
    if (ChainInitialized()) {
        CKey key;
        BB_CHECK(key.MakeNewKey());
        CScript payTo = ChainTestKeyScript(key);
        std::vector<CBlock> mined;
        BB_CHECK(ChainTestMineBlocks(3, payTo, &mined));
        BB_CHECK(ChainHeight() == 3);
        BB_CHECK(mined.size() == 3);

        if (ChainHeight() == 3 && mined.size() == 3) {
            uint256 tipHash = ChainTip()->m_hash;
            std::string workBefore = ChainTip()->m_chainWork.GetHex();

            ShutdownChain();
            BB_CHECK(!ChainInitialized());
            std::string error;
            BB_CHECK(InitChain(&error));
            BB_CHECK(ChainInitialized());

            BB_CHECK(ChainHeight() == 3);
            BB_CHECK(BlockIndexCount() == 4);
            if (ChainHeight() == 3) {
                BB_CHECK(ChainTip()->m_hash == tipHash);
                BB_CHECK_EQUAL_STR(ChainTip()->m_chainWork.GetHex(), workBefore);
                BB_CHECK(ChainAt(1)->m_hash == mined[0].GetHash());
                BB_CHECK(ChainAt(2)->m_prev == ChainAt(1));
                BB_CHECK(ChainAt(1)->m_next == ChainAt(2));
                BB_CHECK(ChainAt(3)->m_next == NULL);
                BB_CHECK(ChainAt(3)->m_chainWork > ChainAt(2)->m_chainWork);

                CTransaction found;
                int height = -1;
                BB_CHECK(FindTransaction(mined[1].m_vtx[0].GetHash(), found, &height));
                BB_CHECK(height == 2);

                // The reopened ledger keeps accepting blocks.
                BB_CHECK(ChainTestExtendTip(0, payTo, NULL));
                BB_CHECK(ChainHeight() == 4);
            }
        }
    }
    ChainTestCloseLedger(dir);
}

BB_TEST(chain_state_next_work_between_retargets) {
    // Synthetic branch on the main network rules; no ledger is involved.
    const CChainParams& params = ParamsFor(NETWORK_MAIN);
    CBlockIndex first;
    first.m_height = 0;
    first.m_bits = params.m_genesisBits;
    first.m_time = params.m_genesisTime;
    CBlockIndex second;
    second.m_prev = &first;
    second.m_height = 1;
    second.m_bits = params.m_genesisBits;
    second.m_time = params.m_genesisTime + (uint32)params.m_targetSpacing;

    BB_CHECK(GetNextWorkRequired(NULL, params) == params.m_genesisBits);
    BB_CHECK(GetNextWorkRequired(&first, params) == first.m_bits);
    BB_CHECK(GetNextWorkRequired(&second, params) == second.m_bits);
}

BB_TEST(chain_state_next_work_at_retarget) {
    // A full period at exactly the intended pace, ending just before a
    // retarget height.
    const CChainParams& params = ParamsFor(NETWORK_MAIN);
    const size_t count = (size_t)params.m_retargetInterval;
    std::vector<CBlockIndex> nodes(count);
    for (size_t i = 0; i < count; ++i) {
        nodes[i].m_prev = i > 0 ? &nodes[i - 1] : NULL;
        nodes[i].m_height = (int)i;
        nodes[i].m_bits = params.m_powLimitBits;
        nodes[i].m_time = params.m_genesisTime + (uint32)i * (uint32)params.m_targetSpacing;
    }
    const CBlockIndex& last = nodes[count - 1];
    BB_CHECK(IsRetargetHeight(last.m_height + 1, params));

    int64 actual = (int64)last.m_time - (int64)nodes[0].m_time;
    BB_CHECK(actual == (int64)(count - 1) * params.m_targetSpacing);
    BB_CHECK(GetNextWorkRequired(&last, params) ==
             CalculateNextWork(last.m_bits, actual, params));

    // One block earlier no retarget is due.
    BB_CHECK(GetNextWorkRequired(&nodes[count - 2], params) == params.m_powLimitBits);

    // The regression network ignores the schedule altogether.
    BB_CHECK(GetNextWorkRequired(&last, ParamsFor(NETWORK_REGNET)) ==
             ParamsFor(NETWORK_REGNET).m_powLimitBits);
}

BB_TEST(chain_state_locator_and_fork) {
    std::string dir = ChainTestOpenLedger("chain_state_locator");
    BB_CHECK(ChainInitialized());
    if (ChainInitialized()) {
        CKey key;
        BB_CHECK(key.MakeNewKey());
        CScript payTo = ChainTestKeyScript(key);
        BB_CHECK(ChainTestMineBlocks(LOCATOR_CHAIN_LENGTH, payTo, NULL));
        BB_CHECK(ChainHeight() == LOCATOR_CHAIN_LENGTH);

        if (ChainHeight() == LOCATOR_CHAIN_LENGTH) {
            std::vector<int> heights;
            LocatorHeights(LOCATOR_CHAIN_LENGTH, heights);

            // The locator of the best chain names exactly those heights.
            CBlockLocator locator = GetLocator(NULL);
            BB_CHECK(locator.m_have.size() == heights.size());
            BB_CHECK(!locator.m_have.empty());
            if (locator.m_have.size() == heights.size() && !heights.empty()) {
                for (size_t i = 0; i < heights.size(); ++i) {
                    CBlockIndex* at = ChainAt(heights[i]);
                    BB_CHECK(at != NULL);
                    if (at != NULL) {
                        BB_CHECK(locator.m_have[i] == at->m_hash);
                    }
                }
                BB_CHECK(locator.m_have[0] == ChainTip()->m_hash);
                BB_CHECK(locator.m_have[locator.m_have.size() - 1] == ChainAt(0)->m_hash);
            }
            BB_CHECK(FindFork(locator) == ChainTip());

            // A locator built from an inner block ends at that block.
            CBlockLocator inner = GetLocator(ChainAt(4));
            BB_CHECK(!inner.m_have.empty());
            if (!inner.m_have.empty()) {
                BB_CHECK(inner.m_have[0] == ChainAt(4)->m_hash);
            }
            BB_CHECK(FindFork(inner) == ChainAt(4));

            // Unknown hashes are skipped; the first known one wins.
            CBlockLocator mixed;
            mixed.m_have.push_back(uint256((uint64)123456));
            mixed.m_have.push_back(ChainAt(5)->m_hash);
            mixed.m_have.push_back(ChainAt(2)->m_hash);
            BB_CHECK(FindFork(mixed) == ChainAt(5));

            // Nothing in common: the first block of the chain.
            CBlockLocator unknown;
            unknown.m_have.push_back(uint256((uint64)654321));
            BB_CHECK(FindFork(unknown) == ChainAt(0));
            BB_CHECK(FindFork(CBlockLocator()) == ChainAt(0));

            // The locator of the first block is that block alone.
            CBlockLocator first = GetLocator(ChainAt(0));
            BB_CHECK(first.m_have.size() == 1);
            if (first.m_have.size() == 1) {
                BB_CHECK(first.m_have[0] == ChainAt(0)->m_hash);
            }
        }
    }
    ChainTestCloseLedger(dir);
}
// refactor merkle branch build
