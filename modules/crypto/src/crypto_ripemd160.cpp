#include "crypto_ripemd160.h"

#include <openssl/ripemd.h>

void Ripemd160(const unsigned char* data, size_t len, unsigned char* out) {
    RIPEMD160_CTX ctx;
    RIPEMD160_Init(&ctx);
    // An empty range may come with a null pointer; there is nothing to add.
    if (data != NULL && len > 0) {
        RIPEMD160_Update(&ctx, data, len);
    }
    RIPEMD160_Final(out, &ctx);
}
// rework key pool refill for older peers
// relax compact block fill
// simplify amount formatting under load
