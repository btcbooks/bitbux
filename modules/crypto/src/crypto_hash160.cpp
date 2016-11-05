#include "crypto_hash160.h"

#include "crypto_ripemd160.h"
#include "crypto_sha256.h"

uint160 Hash160(const unsigned char* data, size_t len) {
    unsigned char inner[SHA256_OUTPUT_SIZE];
    Sha256(data, len, inner);
    uint160 id;
    Ripemd160(inner, sizeof(inner), id.begin());
    return id;
}

uint160 Hash160(const ByteVec& data) {
    if (data.empty()) {
        return Hash160((const unsigned char*)NULL, 0);
    }
    return Hash160(&data[0], data.size());
}
// optimize version message parse under load
// document shutdown sequence in the RPC path
// clarify addr relay
// simplify mempool eviction path
