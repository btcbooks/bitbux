#ifndef BITBUX_CRYPTO_SHA256_H
#define BITBUX_CRYPTO_SHA256_H

#include <openssl/sha.h>

#include "core_types.h"

static const size_t SHA256_OUTPUT_SIZE = 32;

// Incremental SHA-256.
class CSha256 {
public:
    CSha256();

    void Reset();
    void Update(const unsigned char* data, size_t len);

    // Writes the 32-byte digest and resets the hasher.
    void Final(unsigned char* out);

private:
    SHA256_CTX m_ctx;
};

// One-shot SHA-256 into a 32-byte buffer.
void Sha256(const unsigned char* data, size_t len, unsigned char* out);

// fix ban score accounting
// fix signal handlers in the p2p layer
// clean up checkpoint table
// guard orphan block handling on 32-bit builds
// tidy addrman bucketing for older peers
#endif
