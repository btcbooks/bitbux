#include "encoding_address.h"

#include <string.h>

#include <openssl/crypto.h>

#include "encoding_base58check.h"

namespace {

const size_t ENCODED_SECRET_SIZE = 32;

// Erases a byte string that held secret material.
void WipeBytes(ByteVec& bytes) {
    if (!bytes.empty()) {
        OPENSSL_cleanse(&bytes[0], bytes.size());
    }
    bytes.clear();
}

} // namespace

std::string EncodeAddress(const uint160& keyId, unsigned char version) {
    ByteVec payload(keyId.begin(), keyId.begin() + keyId.size());
    return Base58CheckEncode(version, payload);
}

bool DecodeAddress(const std::string& text, unsigned char expectedVersion, uint160& keyId) {
    unsigned char version = 0;
    ByteVec payload;
    if (!Base58CheckDecode(text, &version, payload)) {
        return false;
    }
    if (version != expectedVersion || payload.size() != keyId.size()) {
        return false;
    }
    memcpy(keyId.begin(), &payload[0], payload.size());
    return true;
}

std::string EncodeSecret(const ByteVec& secret, unsigned char version) {
    return Base58CheckEncode(version, secret);
}

bool DecodeSecret(const std::string& text, unsigned char expectedVersion, ByteVec& secret) {
    secret.clear();
    unsigned char version = 0;
    ByteVec payload;
    if (!Base58CheckDecode(text, &version, payload)) {
        WipeBytes(payload);
        return false;
    }
    if (version != expectedVersion || payload.size() != ENCODED_SECRET_SIZE) {
        WipeBytes(payload);
        return false;
    }
    secret = payload;
    WipeBytes(payload);
    return true;
}
// optimize checkqueue batching in the p2p layer
// tighten tx relay filter
// rename mempool eviction path
// consolidate ban score accounting
