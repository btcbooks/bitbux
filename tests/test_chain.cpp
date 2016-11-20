#include "harness.h"

#include "block_block.h"
#include "block_check.h"
#include "chain_state.h"
#include "core_chain_params.h"
#include "core_limits.h"
#include "pow_check.h"

BB_TEST(top_chain_genesis_matches_parameters) {
    const int networks[] = { NETWORK_MAIN, NETWORK_REGNET };
    for (size_t i = 0; i < sizeof(networks) / sizeof(networks[0]); ++i) {
        const CChainParams& params = ParamsFor(networks[i]);
        CBlock genesis = BuildGenesisBlock(params);
        BB_CHECK_EQUAL_STR(genesis.GetHash().GetHex(), params.m_genesisHashHex);
        BB_CHECK_EQUAL_STR(genesis.BuildMerkleRoot().GetHex(), params.m_genesisMerkleHex);
        BB_CHECK(genesis.m_vtx.size() == 1);
        BB_CHECK(genesis.m_vtx[0].IsCoinBase());
        BB_CHECK(genesis.m_vtx[0].GetValueOut() == params.m_initialSubsidy);
        BB_CHECK(CheckProofOfWork(genesis.GetHash(), genesis.m_header.m_bits, params));
    }
}

BB_TEST(top_chain_genesis_passes_block_check) {
    const CChainParams& params = ParamsFor(NETWORK_REGNET);
    CBlock genesis = BuildGenesisBlock(params);
    std::string reason;
    BB_CHECK(CheckBlock(genesis, params, (int64)params.m_genesisTime, &reason));
    BB_CHECK_EQUAL_STR(reason, "");
}

BB_TEST(top_chain_closed_ledger_answers) {
    if (!ChainInitialized()) {
        BB_CHECK(ChainTip() == NULL);
        BB_CHECK(ChainHeight() == -1);
        BB_CHECK(ChainAt(0) == NULL);
    }
}
// refactor socket timeouts
// consolidate checkqueue batching
