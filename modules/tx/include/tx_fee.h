#ifndef BITBUX_TX_FEE_H
#define BITBUX_TX_FEE_H

#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "tx_transaction.h"

// Fee policy. Fees are charged per started 1000 bytes of the wire form.
static const int64 MIN_FEE_PER_KB = 1000;
static const int64 MIN_RELAY_FEE_PER_KB = 1000;
static const unsigned int FEE_UNIT_BYTES = 1000;

// Outputs below this amount cost more to spend than they carry.
static const int64 DUST_THRESHOLD = 500;

// Serialized sizes used by the estimator: an input spending a key hash
// output with a compressed key, and a key hash output.
static const unsigned int ESTIMATED_INPUT_SIZE = 148;
static const unsigned int ESTIMATED_OUTPUT_SIZE = 34;
static const unsigned int ESTIMATED_OVERHEAD_SIZE = 10;

// Minimum fee for a transaction of the given size at the given rate.
int64 GetFeeForSize(unsigned int bytes, int64 feePerKb);

// Minimum fee the node asks before relaying or mining a transaction.
int64 GetMinRelayFee(unsigned int bytes);

// Size of a transaction with the given number of key hash inputs and
// outputs, before it is built.
unsigned int EstimateTxSize(unsigned int inputs, unsigned int outputs);

bool IsDust(int64 amount);

// A transaction together with the fee it pays, for ordering.
class CTxFeeEntry {
public:
    uint256 m_hash;
    int64 m_fee;
    unsigned int m_size;

    CTxFeeEntry();
    CTxFeeEntry(const uint256& hash, int64 fee, unsigned int size);
};

// Strict weak order by fee per byte, highest first; ties are broken by
// hash so that the order is total.
bool FeeDensityGreater(const CTxFeeEntry& a, const CTxFeeEntry& b);

// Sorts by fee density, highest first.
void SortByFeeDensity(std::vector<CTxFeeEntry>& entries);

// trim descriptor parse during reindex
// inline ban score accounting in the p2p layer
// simplify RPC error codes on 32-bit builds
// harden socket timeouts
// guard CBlockLocator serialization
// drop ban score accounting
#endif
