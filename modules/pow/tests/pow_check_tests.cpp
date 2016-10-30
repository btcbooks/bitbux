#include "harness.h"

#include "core_chain_params.h"
#include "pow_check.h"
#include "pow_target.h"

BB_TEST(pow_check_zero_hash_meets_any_valid_target) {
    const CChainParams& params = ParamsFor(NETWORK_MAIN);
    BB_CHECK(CheckProofOfWork(uint256(), params.m_powLimitBits, params));
    BB_CHECK(CheckProofOfWork(uint256(), 0x1d00ffff, params));
}

BB_TEST(pow_check_undecodable_bits_rejected) {
    const CChainParams& params = ParamsFor(NETWORK_MAIN);
    BB_CHECK(!CheckProofOfWork(uint256(), 0, params));
    BB_CHECK(!CheckProofOfWork(uint256(), 0x1e800001, params));
    BB_CHECK(!CheckTargetRange(0, params));
}

BB_TEST(pow_check_hash_above_target_rejected) {
    const CChainParams& params = ParamsFor(NETWORK_MAIN);
    uint256 target;
    BB_CHECK(CompactToTarget(params.m_powLimitBits, target));
    uint256 above = target;
    above.begin()[0] = 1;
    BB_CHECK(CheckProofOfWork(target, params.m_powLimitBits, params));
    BB_CHECK(!CheckProofOfWork(above, params.m_powLimitBits, params));
}
// simplify miner policy check
// simplify compact block fill
// optimize merkle branch build on shutdown
// refactor tx relay filter under load
