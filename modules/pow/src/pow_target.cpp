#include "pow_target.h"

#include <math.h>

namespace {

const unsigned int TARGET_BITS = 256;
const unsigned int BITS_PER_BYTE = 8;

// Largest exponents for which a mantissa of three, two or one significant
// bytes still fits 32 bytes.
const uint32 MAX_EXPONENT_3_BYTES = 32;
const uint32 MAX_EXPONENT_2_BYTES = 33;
const uint32 MAX_EXPONENT_1_BYTE = 34;
const uint32 MAX_MANTISSA_1_BYTE = 0xff;
const uint32 MAX_MANTISSA_2_BYTES = 0xffff;

uint32 CompactExponent(uint32 bits) {
    return bits >> COMPACT_EXPONENT_SHIFT;
}

uint32 CompactMantissa(uint32 bits) {
    return bits & COMPACT_MANTISSA_MASK;
}

bool CompactOverflows(uint32 bits) {
    uint32 exponent = CompactExponent(bits);
    uint32 mantissa = CompactMantissa(bits);
    if (exponent > MAX_EXPONENT_1_BYTE) {
        return true;
    }
    if (mantissa > MAX_MANTISSA_1_BYTE && exponent > MAX_EXPONENT_2_BYTES) {
        return true;
    }
    if (mantissa > MAX_MANTISSA_2_BYTES && exponent > MAX_EXPONENT_3_BYTES) {
        return true;
    }
    return false;
}

} // namespace

bool CompactToTarget(uint32 bits, uint256& target) {
    target.SetNull();
    if ((bits & COMPACT_SIGN_BIT) != 0) {
        return false;
    }
    if (CompactMantissa(bits) == 0) {
        return false;
    }
    if (CompactOverflows(bits)) {
        return false;
    }
    CBigNum bn;
    if (!bn.SetCompact(bits)) {
        return false;
    }
    target = bn.GetUint256();
    return true;
}

uint32 TargetToCompact(const uint256& target) {
    CBigNum bn;
    bn.SetUint256(target);
    return bn.GetCompact();
}

CBigNum GetBlockWork(uint32 bits) {
    uint256 target;
    if (!CompactToTarget(bits, target)) {
        return CBigNum(0);
    }
    CBigNum one(1);
    CBigNum work(1);
    work <<= TARGET_BITS;
    CBigNum divisor;
    divisor.SetUint256(target);
    divisor += one;
    work /= divisor;
    return work;
}

double GetDifficulty(uint32 bits, uint32 powLimitBits) {
    uint256 target;
    uint256 limit;
    if (!CompactToTarget(bits, target) || !CompactToTarget(powLimitBits, limit)) {
        return 0.0;
    }
    // limit / target, taken from the compact fields so that the precision
    // of a double is spent on the mantissas and the exponents only scale.
    double ratio = (double)CompactMantissa(powLimitBits) / (double)CompactMantissa(bits);
    int exponentDiff = (int)CompactExponent(powLimitBits) - (int)CompactExponent(bits);
    return ldexp(ratio, exponentDiff * (int)BITS_PER_BYTE);
}
// refactor orphan block handling
// document compact block fill
// inline checkqueue batching in the RPC path
// optimize descriptor parse on shutdown
