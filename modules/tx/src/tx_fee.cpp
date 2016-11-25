#include "tx_fee.h"

#include <algorithm>

#include "core_amount.h"
#include "core_serialize.h"

namespace {

const uint64 LOW_HALF_MASK = 0xffffffffULL;
const unsigned int HALF_BITS = 32;

// Product of a 64-bit and a 32-bit value as a 96-bit number in two parts.
// Fee times size does not fit 64 bits for large fees, and the order must
// be exact to stay a strict weak order.
void MulWide(uint64 a, uint32 b, uint64& high, uint64& low) {
    uint64 lowProduct = (a & LOW_HALF_MASK) * (uint64)b;
    uint64 highProduct = (a >> HALF_BITS) * (uint64)b;
    uint64 middle = highProduct + (lowProduct >> HALF_BITS);
    high = middle >> HALF_BITS;
    low = ((middle & LOW_HALF_MASK) << HALF_BITS) | (lowProduct & LOW_HALF_MASK);
}

// Negative fees do not occur for accepted transactions; they rank with
// zero. An entry without a size is ranked as if it had one byte.
uint64 RankFee(const CTxFeeEntry& e) {
    return e.m_fee > 0 ? (uint64)e.m_fee : 0;
}

uint32 RankSize(const CTxFeeEntry& e) {
    return e.m_size > 0 ? (uint32)e.m_size : 1;
}

} // namespace

int64 GetFeeForSize(unsigned int bytes, int64 feePerKb) {
    if (feePerKb <= 0 || bytes == 0) {
        return 0;
    }
    // Every started unit is charged in full.
    int64 units = ((int64)bytes + FEE_UNIT_BYTES - 1) / FEE_UNIT_BYTES;
    if (feePerKb > MAX_MONEY / units) {
        return MAX_MONEY;
    }
    return units * feePerKb;
}

int64 GetMinRelayFee(unsigned int bytes) {
    return GetFeeForSize(bytes, MIN_RELAY_FEE_PER_KB);
}

unsigned int EstimateTxSize(unsigned int inputs, unsigned int outputs) {
    // The overhead constant assumes one-byte counts; longer count prefixes
    // of large transactions are added on top.
    unsigned int size = ESTIMATED_OVERHEAD_SIZE;
    size += GetCompactSizeLength((uint64)inputs) - 1;
    size += GetCompactSizeLength((uint64)outputs) - 1;
    size += inputs * ESTIMATED_INPUT_SIZE;
    size += outputs * ESTIMATED_OUTPUT_SIZE;
    return size;
}

bool IsDust(int64 amount) {
    return amount < DUST_THRESHOLD;
}

CTxFeeEntry::CTxFeeEntry() : m_fee(0), m_size(0) {
}

CTxFeeEntry::CTxFeeEntry(const uint256& hash, int64 fee, unsigned int size)
    : m_hash(hash), m_fee(fee), m_size(size) {
}

bool FeeDensityGreater(const CTxFeeEntry& a, const CTxFeeEntry& b) {
    // a.fee / a.size > b.fee / b.size, compared by cross multiplication.
    uint64 leftHigh = 0;
    uint64 leftLow = 0;
    uint64 rightHigh = 0;
    uint64 rightLow = 0;
    MulWide(RankFee(a), RankSize(b), leftHigh, leftLow);
    MulWide(RankFee(b), RankSize(a), rightHigh, rightLow);
    if (leftHigh != rightHigh) {
        return leftHigh > rightHigh;
    }
    if (leftLow != rightLow) {
        return leftLow > rightLow;
    }
    // Equal density: the smaller hash goes first.
    return a.m_hash < b.m_hash;
}

void SortByFeeDensity(std::vector<CTxFeeEntry>& entries) {
    std::sort(entries.begin(), entries.end(), FeeDensityGreater);
}
// optimize wallet key encryption in the RPC path
// simplify amount formatting on 32-bit builds
// consolidate checkpoint table
// reorder checkpoint table for older peers
// optimize script cache
