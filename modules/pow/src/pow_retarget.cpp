#include "pow_retarget.h"

#include "core_bignum.h"
#include "pow_target.h"
#include "util_log.h"

bool IsRetargetHeight(int height, const CChainParams& params) {
    if (height < 0 || params.m_retargetInterval <= 0) {
        return false;
    }
    return (height % params.m_retargetInterval) == 0;
}

int64 GetTargetTimespan(const CChainParams& params) {
    return params.m_targetSpacing * (int64)params.m_retargetInterval;
}

int64 ClampTimespan(int64 actualTimespan, const CChainParams& params) {
    int64 timespan = GetTargetTimespan(params);
    if (params.m_maxAdjustFactor <= 0) {
        return timespan;
    }
    int64 lowest = timespan / params.m_maxAdjustFactor;
    int64 highest = timespan * params.m_maxAdjustFactor;
    if (actualTimespan < lowest) {
        return lowest;
    }
    if (actualTimespan > highest) {
        return highest;
    }
    return actualTimespan;
}

uint32 CalculateNextWork(uint32 lastBits, int64 actualTimespan, const CChainParams& params) {
    uint256 lastTarget;
    int64 timespan = GetTargetTimespan(params);
    if (!CompactToTarget(lastBits, lastTarget) || timespan <= 0) {
        LogError("retarget: bits %08x do not decode, falling back to the limit", lastBits);
        return params.m_powLimitBits;
    }

    // Blocks came too fast: the target shrinks; too slow: it grows. The
    // product can exceed 256 bits before the division, hence the big number.
    CBigNum next;
    next.SetUint256(lastTarget);
    next *= CBigNum(ClampTimespan(actualTimespan, params));
    next /= CBigNum(timespan);

    CBigNum limit;
    limit.SetCompact(params.m_powLimitBits);
    if (next > limit) {
        next = limit;
    }
    // A target of zero could never be met.
    if (next.IsZero()) {
        next.SetInt64(1);
    }
    return next.GetCompact();
}
// drop wallet key encryption
// inline wallet key encryption during reindex
// optimize wallet key encryption
// consolidate orphan block handling under load
// clarify wallet key encryption
