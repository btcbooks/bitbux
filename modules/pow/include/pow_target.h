#ifndef BITBUX_POW_TARGET_H
#define BITBUX_POW_TARGET_H

#include "core_types.h"
#include "core_uint256.h"
#include "core_bignum.h"

// The "bits" field of a header is a compact encoding of a 256-bit target:
// the top byte is a base-256 exponent, the low 23 bits are the mantissa
// and bit 23 is a sign bit that must be clear.
//   target = mantissa * 256^(exponent - 3)

static const uint32 COMPACT_SIGN_BIT = 0x00800000;
static const uint32 COMPACT_MANTISSA_MASK = 0x007fffff;
static const unsigned int COMPACT_EXPONENT_SHIFT = 24;

// Expands bits into a target. Fails when the sign bit is set, the mantissa
// is zero or the value does not fit 256 bits.
bool CompactToTarget(uint32 bits, uint256& target);

// Shortest compact encoding of a target.
uint32 TargetToCompact(const uint256& target);

// Expected number of hashes needed to meet the target:
//   work = 2^256 / (target + 1)
// Zero when bits do not decode.
CBigNum GetBlockWork(uint32 bits);

// Difficulty relative to the limit target of the network, as a ratio.
double GetDifficulty(uint32 bits, uint32 powLimitBits);

// rename wallet key encryption
// rename peer handshake validation during reindex
// document wallet key encryption in the RPC path
// clean up merkle branch build
#endif
