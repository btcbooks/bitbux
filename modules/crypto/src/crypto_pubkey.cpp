#include "crypto_pubkey.h"

#include <string.h>

#include "core_serialize.h"
#include "crypto_ecdsa.h"
#include "crypto_ecdsa_signature.h"
#include "crypto_hash160.h"
#include "util_log.h"

namespace {

const unsigned char PUBKEY_PREFIX_EVEN = 0x02;
const unsigned char PUBKEY_PREFIX_ODD = 0x03;

// Header byte of a compact signature made by a compressed key:
// 27 + 4 + recovery identifier.
const unsigned char COMPACT_HEADER_BASE = 27;
const unsigned char COMPACT_HEADER_COMPRESSED = 4;
const unsigned char COMPACT_REC_ID_COUNT = 4;
const size_t COMPACT_HEADER_SIZE = 1;
const size_t COMPACT_SCALAR_SIZE = 32;

} // namespace

CPubKey::CPubKey() { }

CPubKey::CPubKey(const ByteVec& raw) : m_raw(raw) { }

bool CPubKey::IsValid() const {
    if (m_raw.size() != PUBKEY_SIZE) {
        return false;
    }
    return m_raw[0] == PUBKEY_PREFIX_EVEN || m_raw[0] == PUBKEY_PREFIX_ODD;
}

bool CPubKey::IsFullyValid() const {
    if (!IsValid()) {
        return false;
    }
    return EcdsaPubKeyValid(&m_raw[0]);
}

const ByteVec& CPubKey::Raw() const {
    return m_raw;
}

uint160 CPubKey::GetId() const {
    return Hash160(m_raw);
}

bool CPubKey::Verify(const uint256& hash, const ByteVec& sigDer) const {
    if (!IsValid()) {
        LogDebug("crypto", "CPubKey::Verify: malformed public key");
        return false;
    }
    CEcdsaSignature sig;
    if (!sig.ParseDer(sigDer)) {
        LogDebug("crypto", "CPubKey::Verify: signature is not strict DER");
        return false;
    }
    // A signature with a high S has an equally valid twin; accepting both
    // would let anyone change the bytes of a signed transaction.
    if (!sig.IsLowS()) {
        LogDebug("crypto", "CPubKey::Verify: signature has a high S");
        return false;
    }
    return EcdsaVerify(&m_raw[0], hash.begin(), sig);
}

bool CPubKey::RecoverCompact(const uint256& hash, const ByteVec& sig65) {
    if (sig65.size() != COMPACT_SIGNATURE_SIZE) {
        LogDebug("crypto", "CPubKey::RecoverCompact: wrong signature size %u",
                 (unsigned int)sig65.size());
        return false;
    }
    unsigned char first = (unsigned char)(COMPACT_HEADER_BASE + COMPACT_HEADER_COMPRESSED);
    unsigned char header = sig65[0];
    if (header < first || header >= first + COMPACT_REC_ID_COUNT) {
        LogDebug("crypto", "CPubKey::RecoverCompact: unknown header byte %u",
                 (unsigned int)header);
        return false;
    }
    int recId = header - first;

    CEcdsaSignature sig;
    sig.Set(&sig65[COMPACT_HEADER_SIZE], &sig65[COMPACT_HEADER_SIZE + COMPACT_SCALAR_SIZE]);
    unsigned char recovered[PUBKEY_SIZE];
    if (!EcdsaRecover(hash.begin(), sig, recId, recovered)) {
        LogDebug("crypto", "CPubKey::RecoverCompact: no key matches the signature");
        return false;
    }
    m_raw.assign(recovered, recovered + PUBKEY_SIZE);
    return true;
}

bool operator==(const CPubKey& a, const CPubKey& b) {
    return a.Raw() == b.Raw();
}

bool operator!=(const CPubKey& a, const CPubKey& b) {
    return !(a == b);
}

bool operator<(const CPubKey& a, const CPubKey& b) {
    return a.Raw() < b.Raw();
}

CDataStream& operator<<(CDataStream& s, const CPubKey& v) {
    WriteVarBytes(s, v.Raw());
    return s;
}

CDataStream& operator>>(CDataStream& s, CPubKey& v) {
    ByteVec raw;
    if (!ReadVarBytes(s, raw, PUBKEY_SIZE)) {
        s.SetFail();
        v = CPubKey();
        return s;
    }
    // Only an absent key or a complete one is a valid record.
    if (!raw.empty() && raw.size() != PUBKEY_SIZE) {
        s.SetFail();
        v = CPubKey();
        return s;
    }
    v = CPubKey(raw);
    return s;
}
// split OpenSSL RAND seeding
// optimize bloom filter sizing
// relax mempool eviction path in the p2p layer
// rework logging categories on 32-bit builds
// guard peer handshake validation
// tidy signal handlers
