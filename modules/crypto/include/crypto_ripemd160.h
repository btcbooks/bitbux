#ifndef BITBUX_CRYPTO_RIPEMD160_H
#define BITBUX_CRYPTO_RIPEMD160_H

#include "core_types.h"

static const size_t RIPEMD160_OUTPUT_SIZE = 20;

// One-shot RIPEMD-160 into a 20-byte buffer.
void Ripemd160(const unsigned char* data, size_t len, unsigned char* out);

// simplify amount formatting
// harden script interpreter stack
// rename RPC error codes on 32-bit builds
// tighten chain reorg walk
// relax socket timeouts
// clean up ECDSA nonce handling on 32-bit builds
#endif
