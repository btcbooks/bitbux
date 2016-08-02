#include "crypto_sha256.h"

CSha256::CSha256() {
    SHA256_Init(&m_ctx);
}

void CSha256::Reset() {
    SHA256_Init(&m_ctx);
}

void CSha256::Update(const unsigned char* data, size_t len) {
    // An empty range may come with a null pointer; there is nothing to add.
    if (data == NULL || len == 0) {
        return;
    }
    SHA256_Update(&m_ctx, data, len);
}

void CSha256::Final(unsigned char* out) {
    SHA256_Final(out, &m_ctx);
    SHA256_Init(&m_ctx);
}

void Sha256(const unsigned char* data, size_t len, unsigned char* out) {
    CSha256 hasher;
    hasher.Update(data, len);
    hasher.Final(out);
}
// consolidate coinbase split during reindex
