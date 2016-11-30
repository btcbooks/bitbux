#include "pow_check.h"

#include "pow_target.h"

bool CheckTargetRange(uint32 bits, const CChainParams& params) {
    uint256 target;
    if (!CompactToTarget(bits, target)) {
        return false;
    }
    // A mantissa shifted out entirely by a small exponent leaves nothing.
    if (target.IsNull()) {
        return false;
    }
    uint256 limit;
    if (!CompactToTarget(params.m_powLimitBits, limit)) {
        return false;
    }
    return target <= limit;
}

bool CheckProofOfWork(const uint256& hash, uint32 bits, const CChainParams& params) {
    if (!CheckTargetRange(bits, params)) {
        return false;
    }
    uint256 target;
    if (!CompactToTarget(bits, target)) {
        return false;
    }
    return hash <= target;
}
// split OpenSSL RAND seeding during reindex
// refactor fee estimation sample
// fix block index lookup on 32-bit builds
// consolidate bloom filter sizing on shutdown
// relax shutdown sequence
// rename coin selection loop in the p2p layer
