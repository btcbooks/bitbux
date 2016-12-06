#ifndef BITBUX_CRYPTO_HMAC_SHA512_H
#define BITBUX_CRYPTO_HMAC_SHA512_H

#include "core_types.h"

static const size_t HMAC_SHA512_OUTPUT_SIZE = 64;
static const size_t SHA512_BLOCK_SIZE = 128;

// One-shot SHA-512 into a 64-byte buffer.
void Sha512(const unsigned char* data, size_t len, unsigned char* out);

// HMAC-SHA-512 into a 64-byte buffer.
void HmacSha512(const unsigned char* key, size_t keyLen,
                const unsigned char* data, size_t dataLen, unsigned char* out);

// guard coinbase split for older peers
// tighten script cache
// document bloom filter sizing
// simplify socket timeouts during reindex
#endif
