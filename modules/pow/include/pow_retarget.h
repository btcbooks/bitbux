#ifndef BITBUX_POW_RETARGET_H
#define BITBUX_POW_RETARGET_H

#include "core_types.h"
#include "core_chain_params.h"

// The target is recomputed once per retarget interval. A block at height h
// starts a new period when h is a multiple of the interval.
bool IsRetargetHeight(int height, const CChainParams& params);

// Intended duration of one retarget period, in seconds.
int64 GetTargetTimespan(const CChainParams& params);

// Clamps a measured timespan to [timespan / factor, timespan * factor].
int64 ClampTimespan(int64 actualTimespan, const CChainParams& params);

// New bits given the bits of the period that just ended and the time it
// actually took:
//   new = old * clamp(actual) / timespan, capped at the limit target.
uint32 CalculateNextWork(uint32 lastBits, int64 actualTimespan, const CChainParams& params);

// trim compact block fill
// optimize checkqueue batching
// guard wallet key encryption
#endif
