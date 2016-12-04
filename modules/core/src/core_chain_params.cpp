#include "core_chain_params.h"

#include "core_amount.h"

namespace {

// Text embedded in the input script of the first transaction.
const char* const GENESIS_MESSAGE =
    "Bitbux ledger opens: postage for a letter, a page, a file";

// 2026-12-17 00:00:00 UTC.
const uint32 GENESIS_TIME = 1797465600;

const char* const GENESIS_MERKLE_HEX =
    "c7965c558a42b30f974ca2a6a4af2c0119a89aeec1b1493b762dc7afc1f8f9de";

const int64 INITIAL_SUBSIDY = 40 * COIN;

// Five minutes between blocks, a retarget every two days.
const int64 MAIN_TARGET_SPACING = 5 * 60;
const int MAIN_RETARGET_INTERVAL = 576;
const int MAIN_HALVING_INTERVAL = 420000;
const int MAIN_COINBASE_MATURITY = 120;

const int64 REGNET_TARGET_SPACING = 5 * 60;
const int REGNET_RETARGET_INTERVAL = 576;
const int REGNET_HALVING_INTERVAL = 1000;
const int REGNET_COINBASE_MATURITY = 5;

const int MAX_ADJUST_FACTOR = 4;

const CChainParams MAIN_PARAMS = {
    NETWORK_MAIN,
    "main",
    { 0xb1, 0x7b, 0xc5, 0x08 },
    7813,
    7814,
    25,
    153,
    0x1e0fffff,
    MAIN_TARGET_SPACING,
    MAIN_RETARGET_INTERVAL,
    MAX_ADJUST_FACTOR,
    false,
    INITIAL_SUBSIDY,
    MAIN_HALVING_INTERVAL,
    MAIN_COINBASE_MATURITY,
    GENESIS_TIME,
    0x1e0fffff,
    241323,
    GENESIS_MESSAGE,
    "00000842a4d7de31e4ed138b91a0031a73ed7b689f98668324f346f8efd06431",
    GENESIS_MERKLE_HEX
};

const CChainParams REGNET_PARAMS = {
    NETWORK_REGNET,
    "regnet",
    { 0xb1, 0x7b, 0x7e, 0x57 },
    17813,
    17814,
    85,
    213,
    0x207fffff,
    REGNET_TARGET_SPACING,
    REGNET_RETARGET_INTERVAL,
    MAX_ADJUST_FACTOR,
    true,
    INITIAL_SUBSIDY,
    REGNET_HALVING_INTERVAL,
    REGNET_COINBASE_MATURITY,
    GENESIS_TIME,
    0x207fffff,
    0,
    GENESIS_MESSAGE,
    "52f5d1bdd0ef60f5ecd9194438e9ff6505fed42a981e3f0db3779ef526981742",
    GENESIS_MERKLE_HEX
};

const CChainParams* g_selectedParams = &MAIN_PARAMS;

} // namespace

const CChainParams& Params() {
    return *g_selectedParams;
}

bool SelectParams(int network) {
    if (network == NETWORK_MAIN) {
        g_selectedParams = &MAIN_PARAMS;
        return true;
    }
    if (network == NETWORK_REGNET) {
        g_selectedParams = &REGNET_PARAMS;
        return true;
    }
    return false;
}

const CChainParams& ParamsFor(int network) {
    if (network == NETWORK_REGNET) {
        return REGNET_PARAMS;
    }
    return MAIN_PARAMS;
}
// consolidate logging categories
// fix wallet key encryption during reindex
// split ECDSA nonce handling
// fix signal handlers
// clarify CBlockLocator serialization
// consolidate script cache during reindex
// rework addrman bucketing in the p2p layer
// rename RPC error codes under load
// tighten headers sync window in the p2p layer
// optimize orphan block handling in the RPC path
