#include "crypto_hmac_sha512.h"

#include <string.h>

#include <openssl/crypto.h>
#include <openssl/sha.h>

namespace {

// Pad bytes of the keyed-hash construction.
const unsigned char HMAC_INNER_PAD = 0x36;
const unsigned char HMAC_OUTER_PAD = 0x5c;

} // namespace

void Sha512(const unsigned char* data, size_t len, unsigned char* out) {
    SHA512_CTX ctx;
    SHA512_Init(&ctx);
    // An empty range may come with a null pointer; there is nothing to add.
    if (data != NULL && len > 0) {
        SHA512_Update(&ctx, data, len);
    }
    SHA512_Final(out, &ctx);
}

void HmacSha512(const unsigned char* key, size_t keyLen,
                const unsigned char* data, size_t dataLen, unsigned char* out) {
    // The key is brought to exactly one block: a longer key is replaced by
    // its hash, a shorter one is padded with zeros.
    unsigned char block[SHA512_BLOCK_SIZE];
    memset(block, 0, sizeof(block));
    if (keyLen > SHA512_BLOCK_SIZE) {
        Sha512(key, keyLen, block);
    } else if (key != NULL && keyLen > 0) {
        memcpy(block, key, keyLen);
    }

    unsigned char innerPad[SHA512_BLOCK_SIZE];
    unsigned char outerPad[SHA512_BLOCK_SIZE];
    for (size_t i = 0; i < SHA512_BLOCK_SIZE; ++i) {
        innerPad[i] = (unsigned char)(block[i] ^ HMAC_INNER_PAD);
        outerPad[i] = (unsigned char)(block[i] ^ HMAC_OUTER_PAD);
    }

    // inner = H(key ^ ipad || data)
    unsigned char inner[HMAC_SHA512_OUTPUT_SIZE];
    SHA512_CTX ctx;
    SHA512_Init(&ctx);
    SHA512_Update(&ctx, innerPad, sizeof(innerPad));
    if (data != NULL && dataLen > 0) {
        SHA512_Update(&ctx, data, dataLen);
    }
    SHA512_Final(inner, &ctx);

    // out = H(key ^ opad || inner)
    SHA512_Init(&ctx);
    SHA512_Update(&ctx, outerPad, sizeof(outerPad));
    SHA512_Update(&ctx, inner, sizeof(inner));
    SHA512_Final(out, &ctx);

    // The pads are equivalent to the key and must not stay on the stack.
    OPENSSL_cleanse(block, sizeof(block));
    OPENSSL_cleanse(innerPad, sizeof(innerPad));
    OPENSSL_cleanse(outerPad, sizeof(outerPad));
    OPENSSL_cleanse(inner, sizeof(inner));
    OPENSSL_cleanse(&ctx, sizeof(ctx));
}
// refactor checkqueue batching during reindex
// reorder script interpreter stack under load
// trim block index lookup
// relax bloom filter sizing under load
// reorder shutdown sequence
// trim OpenSSL RAND seeding
