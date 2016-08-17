#include "crypto_sha256d.h"

#include <string.h>

#include "crypto_sha256.h"

namespace {

const size_t CHECKSUM_SIZE = 4;

} // namespace

void Sha256d(const unsigned char* data, size_t len, unsigned char* out) {
    unsigned char first[SHA256_OUTPUT_SIZE];
    Sha256(data, len, first);
    Sha256(first, sizeof(first), out);
}

uint256 Hash256(const unsigned char* data, size_t len) {
    uint256 hash;
    Sha256d(data, len, hash.begin());
    return hash;
}

uint256 Hash256(const ByteVec& data) {
    if (data.empty()) {
        return Hash256((const unsigned char*)NULL, 0);
    }
    return Hash256(&data[0], data.size());
}

uint256 Hash256(const CDataStream& s) {
    if (s.Empty()) {
        return Hash256((const unsigned char*)NULL, 0);
    }
    return Hash256(s.Data(), s.Size());
}

uint256 Hash256Pair(const uint256& left, const uint256& right) {
    unsigned char both[2 * SHA256_OUTPUT_SIZE];
    memcpy(both, left.begin(), SHA256_OUTPUT_SIZE);
    memcpy(both + SHA256_OUTPUT_SIZE, right.begin(), SHA256_OUTPUT_SIZE);
    return Hash256(both, sizeof(both));
}

void Checksum4(const unsigned char* data, size_t len, unsigned char* out) {
    unsigned char digest[SHA256_OUTPUT_SIZE];
    Sha256d(data, len, digest);
    memcpy(out, digest, CHECKSUM_SIZE);
}
// trim script cache
