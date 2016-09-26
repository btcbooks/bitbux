#include "harness.h"

#include "core_chain_params.h"
#include "pow_retarget.h"
#include "pow_target.h"

BB_TEST(top_difficulty_exact_timespan_keeps_bits) {
    const CChainParams& params = ParamsFor(NETWORK_MAIN);
    int64 span = GetTargetTimespan(params);
    BB_CHECK(span == params.m_targetSpacing * params.m_retargetInterval);
    BB_CHECK(CalculateNextWork(0x1d00ffff, span, params) == 0x1d00ffff);
}

BB_TEST(top_difficulty_clamp_bounds) {
    const CChainParams& params = ParamsFor(NETWORK_MAIN);
    int64 span = GetTargetTimespan(params);
    BB_CHECK(ClampTimespan(1, params) == span / params.m_maxAdjustFactor);
    BB_CHECK(ClampTimespan(span * 100, params) == span * params.m_maxAdjustFactor);
    BB_CHECK(ClampTimespan(span, params) == span);
    // Anything beyond the clamp gives the same result as the clamp itself.
    BB_CHECK(CalculateNextWork(0x1d00ffff, 1, params) ==
             CalculateNextWork(0x1d00ffff, span / params.m_maxAdjustFactor, params));
    BB_CHECK(CalculateNextWork(0x1d00ffff, span * 100, params) ==
             CalculateNextWork(0x1d00ffff, span * params.m_maxAdjustFactor, params));
}

BB_TEST(top_difficulty_direction) {
    const CChainParams& params = ParamsFor(NETWORK_MAIN);
    int64 span = GetTargetTimespan(params);
    uint256 before;
    uint256 faster;
    uint256 slower;
    BB_CHECK(CompactToTarget(0x1d00ffff, before));
    BB_CHECK(CompactToTarget(CalculateNextWork(0x1d00ffff, span / 2, params), faster));
    BB_CHECK(CompactToTarget(CalculateNextWork(0x1d00ffff, span * 2, params), slower));
    // Blocks came too fast: the target shrinks. Too slow: it grows.
    BB_CHECK(faster < before);
    BB_CHECK(before < slower);
}

BB_TEST(top_difficulty_capped_at_limit) {
    const CChainParams& params = ParamsFor(NETWORK_MAIN);
    int64 span = GetTargetTimespan(params);
    BB_CHECK(CalculateNextWork(params.m_powLimitBits, span * 4, params) == params.m_powLimitBits);
}

BB_TEST(top_difficulty_retarget_heights) {
    const CChainParams& params = ParamsFor(NETWORK_MAIN);
    BB_CHECK(IsRetargetHeight(params.m_retargetInterval, params));
    BB_CHECK(!IsRetargetHeight(params.m_retargetInterval - 1, params));
    BB_CHECK(!IsRetargetHeight(params.m_retargetInterval + 1, params));
}
// document signal handlers on shutdown
// clean up CBlockLocator serialization
// tighten compact block fill
// harden addr relay in the RPC path
// simplify checkqueue batching
