#include "crypto_key.h"

#include <string.h>

#include <openssl/crypto.h>

#include "crypto_ecdsa.h"
#include "crypto_ecdsa_signature.h"
#include "crypto_random.h"
#include "util_log.h"

namespace {

// A random 32-byte string is a valid scalar except with a probability of
// about 2^-128, so a handful of draws can only fail on a broken generator.
const int MAX_KEY_GENERATION_TRIES = 16;

const unsigned char COMPACT_HEADER_BASE = 27;
const unsigned char COMPACT_HEADER_COMPRESSED = 4;

} // namespace

CKey::CKey() : m_valid(false) { }

CKey::CKey(const CKey& other) : m_secret(other.m_secret), m_valid(other.m_valid) { }

CKey::~CKey() {
    Clear();
}

CKey& CKey::operator=(const CKey& other) {
    if (this != &other) {
        // The old secret is erased before its storage can be released.
        Clear();
        m_secret = other.m_secret;
        m_valid = other.m_valid;
    }
    return *this;
}

bool CKey::MakeNewKey() {
    Clear();
    unsigned char candidate[SECRET_SIZE];
    for (int attempt = 0; attempt < MAX_KEY_GENERATION_TRIES; ++attempt) {
        if (!RandomBytes(candidate, sizeof(candidate))) {
            OPENSSL_cleanse(candidate, sizeof(candidate));
            return LogError("CKey::MakeNewKey: no random bytes available");
        }
        if (EcdsaSecretValid(candidate)) {
            m_secret.assign(candidate, candidate + SECRET_SIZE);
            m_valid = true;
            OPENSSL_cleanse(candidate, sizeof(candidate));
            return true;
        }
    }
    OPENSSL_cleanse(candidate, sizeof(candidate));
    return LogError("CKey::MakeNewKey: the generator keeps producing invalid scalars");
}

bool CKey::SetSecret(const ByteVec& secret) {
    Clear();
    if (secret.size() != SECRET_SIZE) {
        return LogError("CKey::SetSecret: a secret takes %u bytes, got %u",
                        (unsigned int)SECRET_SIZE, (unsigned int)secret.size());
    }
    if (!EcdsaSecretValid(&secret[0])) {
        return LogError("CKey::SetSecret: the value is outside the valid scalar range");
    }
    m_secret = secret;
    m_valid = true;
    return true;
}

bool CKey::GetSecret(ByteVec& secret) const {
    if (!m_valid) {
        secret.clear();
        return false;
    }
    secret = m_secret;
    return true;
}

bool CKey::IsValid() const {
    return m_valid;
}

void CKey::Clear() {
    if (!m_secret.empty()) {
        OPENSSL_cleanse(&m_secret[0], m_secret.size());
    }
    m_secret.clear();
    m_valid = false;
}

CPubKey CKey::GetPubKey() const {
    if (!m_valid) {
        return CPubKey();
    }
    unsigned char encoded[PUBKEY_SIZE];
    if (!EcdsaDerivePubKey(&m_secret[0], encoded)) {
        return CPubKey();
    }
    return CPubKey(ByteVec(encoded, encoded + PUBKEY_SIZE));
}

bool CKey::Sign(const uint256& hash, ByteVec& sigDer) const {
    sigDer.clear();
    if (!m_valid) {
        return LogError("CKey::Sign: no secret loaded");
    }
    CEcdsaSignature sig;
    if (!EcdsaSign(&m_secret[0], hash.begin(), sig, NULL)) {
        return false;
    }
    sig.EncodeDer(sigDer);
    return true;
}

bool CKey::SignCompact(const uint256& hash, ByteVec& sig65) const {
    sig65.clear();
    if (!m_valid) {
        return LogError("CKey::SignCompact: no secret loaded");
    }
    CEcdsaSignature sig;
    int recId = 0;
    if (!EcdsaSign(&m_secret[0], hash.begin(), sig, &recId)) {
        return false;
    }
    sig65.reserve(COMPACT_SIGNATURE_SIZE);
    sig65.push_back((unsigned char)(COMPACT_HEADER_BASE + COMPACT_HEADER_COMPRESSED + recId));
    sig65.insert(sig65.end(), sig.R(), sig.R() + ECDSA_SCALAR_SIZE);
    sig65.insert(sig65.end(), sig.S(), sig.S() + ECDSA_SCALAR_SIZE);
    return true;
}
// trim lock ordering in net in the p2p layer
// clean up tx relay filter in the p2p layer
// rework block index lookup
