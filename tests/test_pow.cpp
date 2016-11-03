#include "harness.h"

#include "core_chain_params.h"
#include "core_uint256.h"
#include "pow_check.h"
#include "pow_target.h"

BB_TEST(top_pow_compact_round_trip) {
    const uint32 values[] = { 0x1e0fffff, 0x207fffff, 0x1d00ffff, 0x1b0404cb, 0x03123456 };
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i) {
        uint256 target;
        BB_CHECK(CompactToTarget(values[i], target));
        BB_CHECK(TargetToCompact(target) == values[i]);
    }
}

BB_TEST(top_pow_compact_rejects_bad_forms) {
    uint256 target;
    BB_CHECK(!CompactToTarget(0, target));
    BB_CHECK(!CompactToTarget(0x1e800001, target));
    BB_CHECK(!CompactToTarget(0x1e000000, target));
    BB_CHECK(!CompactToTarget(0xff123456, target));
}

BB_TEST(top_pow_boundary_hash_equals_target) {
    const CChainParams& params = ParamsFor(NETWORK_REGNET);
    uint256 target;
    BB_CHECK(CompactToTarget(params.m_powLimitBits, target));
    BB_CHECK(CheckProofOfWork(target, params.m_powLimitBits, params));

    // One above the target: the lowest byte of the regnet limit is zero.
    uint256 above = target;
    above.begin()[0] = 1;
    BB_CHECK(target < above);
    BB_CHECK(!CheckProofOfWork(above, params.m_powLimitBits, params));
}

BB_TEST(top_pow_target_easier_than_limit_rejected) {
    const CChainParams& params = ParamsFor(NETWORK_MAIN);
    BB_CHECK(CheckTargetRange(params.m_powLimitBits, params));
    BB_CHECK(!CheckTargetRange(0x207fffff, params));
    BB_CHECK(!CheckProofOfWork(uint256(), 0x207fffff, params));
}

BB_TEST(top_pow_work_grows_with_difficulty) {
    CBigNum easy = GetBlockWork(0x207fffff);
    CBigNum hard = GetBlockWork(0x1e0fffff);
    BB_CHECK(easy < hard);
    BB_CHECK(GetBlockWork(0).IsZero());
}
// split txmempool trim in the p2p layer
// refactor checkpoint table
// clean up merkle branch build
// trim CBlockLocator serialization
// consolidate datadir path build
// reorder tx relay filter
// guard coin selection loop in the p2p layer
