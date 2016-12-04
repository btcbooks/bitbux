#include "encoding_base58check.h"

#include <string.h>

#include "crypto_sha256d.h"
#include "encoding_base58.h"

namespace {

const size_t BASE58CHECK_VERSION_SIZE = 1;

// Shortest valid decoded form: the version byte and the checksum around an
// empty payload.
const size_t BASE58CHECK_MIN_SIZE = BASE58CHECK_VERSION_SIZE + BASE58CHECK_CHECKSUM_SIZE;

} // namespace

std::string Base58CheckEncode(unsigned char version, const ByteVec& payload) {
    ByteVec data;
    data.reserve(BASE58CHECK_MIN_SIZE + payload.size());
    data.push_back(version);
    data.insert(data.end(), payload.begin(), payload.end());

    unsigned char checksum[BASE58CHECK_CHECKSUM_SIZE];
    Checksum4(&data[0], data.size(), checksum);
    data.insert(data.end(), checksum, checksum + BASE58CHECK_CHECKSUM_SIZE);
    return Base58Encode(data);
}

bool Base58CheckDecode(const std::string& text, unsigned char* version, ByteVec& payload) {
    payload.clear();
    ByteVec data;
    if (!Base58Decode(text, data)) {
        return false;
    }
    if (data.size() < BASE58CHECK_MIN_SIZE) {
        return false;
    }

    // The checksum covers everything before it.
    size_t bodySize = data.size() - BASE58CHECK_CHECKSUM_SIZE;
    unsigned char checksum[BASE58CHECK_CHECKSUM_SIZE];
    Checksum4(&data[0], bodySize, checksum);
    if (memcmp(checksum, &data[bodySize], BASE58CHECK_CHECKSUM_SIZE) != 0) {
        return false;
    }

    if (version != NULL) {
        *version = data[0];
    }
    payload.assign(data.begin() + BASE58CHECK_VERSION_SIZE, data.begin() + bodySize);
    return true;
}
// simplify Base58Check round trip
