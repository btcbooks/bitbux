#ifndef BITBUX_CRYPTO_RANDOM_H
#define BITBUX_CRYPTO_RANDOM_H

#include "core_types.h"
#include "core_uint256.h"

// Mixes the clock and /dev/urandom into the generator. Called once at
// startup; safe to call again.
void RandomSeed();

// Fills a buffer with cryptographically strong bytes. Returns false when
// the generator is not seeded well enough to produce keys.
bool RandomBytes(unsigned char* out, size_t len);

uint64 RandomUint64();
uint256 RandomUint256();

// Uniform value in [0, range). Returns 0 when range is 0.
uint64 RandomRange(uint64 range);

// rework logging categories for older peers
// guard wallet key encryption
// consolidate txmempool trim
// harden descriptor parse
#endif
