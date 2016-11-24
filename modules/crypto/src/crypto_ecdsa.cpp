#include "crypto_ecdsa.h"

#include <string.h>

#include <openssl/bn.h>
#include <openssl/crypto.h>
#include <openssl/ec.h>
#include <openssl/ecdsa.h>
#include <openssl/obj_mac.h>
#include <openssl/opensslv.h>

#include "util_log.h"

namespace {

const size_t EC_PUBKEY_SIZE = 33;
const size_t EC_HASH_SIZE = 32;
const unsigned char EC_PREFIX_EVEN = 0x02;
const unsigned char EC_PREFIX_ODD = 0x03;

// A recovery identifier has two bits: the parity of the Y coordinate of
// the nonce point and whether its X coordinate overflowed the group order.
const int REC_ID_COUNT = 4;
const int REC_ID_PARITY_MASK = 1;
const int REC_ID_OVERFLOW_SHIFT = 1;

// The holders below release an OpenSSL object when they leave scope, so
// that no return path can leak one.

class CBnCtxHolder {
public:
    CBnCtxHolder() : m_ctx(BN_CTX_new()) {
        if (m_ctx != NULL) {
            BN_CTX_start(m_ctx);
        }
    }
    ~CBnCtxHolder() {
        if (m_ctx != NULL) {
            BN_CTX_end(m_ctx);
            BN_CTX_free(m_ctx);
        }
    }
    BN_CTX* Get() const {
        return m_ctx;
    }

private:
    CBnCtxHolder(const CBnCtxHolder&);
    CBnCtxHolder& operator=(const CBnCtxHolder&);

    BN_CTX* m_ctx;
};

class CGroupHolder {
public:
    CGroupHolder() : m_group(EC_GROUP_new_by_curve_name(NID_secp256k1)) { }
    ~CGroupHolder() {
        if (m_group != NULL) {
            EC_GROUP_free(m_group);
        }
    }
    const EC_GROUP* Get() const {
        return m_group;
    }

private:
    CGroupHolder(const CGroupHolder&);
    CGroupHolder& operator=(const CGroupHolder&);

    EC_GROUP* m_group;
};

class CPointHolder {
public:
    explicit CPointHolder(const EC_GROUP* group)
        : m_point(group != NULL ? EC_POINT_new(group) : NULL) { }
    ~CPointHolder() {
        if (m_point != NULL) {
            EC_POINT_free(m_point);
        }
    }
    EC_POINT* Get() const {
        return m_point;
    }

private:
    CPointHolder(const CPointHolder&);
    CPointHolder& operator=(const CPointHolder&);

    EC_POINT* m_point;
};

// Owns a number that may hold secret material; it is wiped when released.
class CSecretBnHolder {
public:
    CSecretBnHolder(const unsigned char* data, size_t len)
        : m_bn(BN_bin2bn(data, (int)len, NULL)) { }
    ~CSecretBnHolder() {
        if (m_bn != NULL) {
            BN_clear_free(m_bn);
        }
    }
    BIGNUM* Get() const {
        return m_bn;
    }

private:
    CSecretBnHolder(const CSecretBnHolder&);
    CSecretBnHolder& operator=(const CSecretBnHolder&);

    BIGNUM* m_bn;
};

class CEcKeyHolder {
public:
    CEcKeyHolder() : m_key(EC_KEY_new_by_curve_name(NID_secp256k1)) { }
    ~CEcKeyHolder() {
        if (m_key != NULL) {
            EC_KEY_free(m_key);
        }
    }
    EC_KEY* Get() const {
        return m_key;
    }

private:
    CEcKeyHolder(const CEcKeyHolder&);
    CEcKeyHolder& operator=(const CEcKeyHolder&);

    EC_KEY* m_key;
};

class CEcdsaSigHolder {
public:
    explicit CEcdsaSigHolder(ECDSA_SIG* sig) : m_sig(sig) { }
    ~CEcdsaSigHolder() {
        if (m_sig != NULL) {
            ECDSA_SIG_free(m_sig);
        }
    }
    ECDSA_SIG* Get() const {
        return m_sig;
    }

private:
    CEcdsaSigHolder(const CEcdsaSigHolder&);
    CEcdsaSigHolder& operator=(const CEcdsaSigHolder&);

    ECDSA_SIG* m_sig;
};

// Writes a non-negative number as exactly 32 big-endian bytes.
bool BnToScalar(const BIGNUM* bn, unsigned char* out32) {
    if (bn == NULL || BN_is_negative(bn)) {
        return false;
    }
    int bytes = BN_num_bytes(bn);
    if (bytes < 0 || (size_t)bytes > ECDSA_SCALAR_SIZE) {
        return false;
    }
    memset(out32, 0, ECDSA_SCALAR_SIZE);
    if (bytes > 0) {
        BN_bn2bin(bn, out32 + (ECDSA_SCALAR_SIZE - (size_t)bytes));
    }
    return true;
}

// Both scalars of a signature must be in [1, order - 1].
bool SignatureScalarsValid(const CEcdsaSignature& sig) {
    if (EcdsaScalarIsZero(sig.R()) || EcdsaScalarIsZero(sig.S())) {
        return false;
    }
    return EcdsaScalarCompare(sig.R(), ECDSA_GROUP_ORDER) < 0 &&
           EcdsaScalarCompare(sig.S(), ECDSA_GROUP_ORDER) < 0;
}

bool PubKeyPrefixValid(const unsigned char* pubkey33) {
    return pubkey33[0] == EC_PREFIX_EVEN || pubkey33[0] == EC_PREFIX_ODD;
}

// Writes the compressed encoding of a point.
bool PointToPubKey(const EC_GROUP* group, const EC_POINT* point, BN_CTX* ctx,
                   unsigned char* pubkey33) {
    size_t written = EC_POINT_point2oct(group, point, POINT_CONVERSION_COMPRESSED,
                                        pubkey33, EC_PUBKEY_SIZE, ctx);
    return written == EC_PUBKEY_SIZE;
}

// Moves the two scalars of a signature into a library signature object.
bool FillNativeSignature(ECDSA_SIG* native, const CEcdsaSignature& sig) {
#if OPENSSL_VERSION_NUMBER >= 0x10100000L
    BIGNUM* r = BN_bin2bn(sig.R(), (int)ECDSA_SCALAR_SIZE, NULL);
    BIGNUM* s = BN_bin2bn(sig.S(), (int)ECDSA_SCALAR_SIZE, NULL);
    if (r == NULL || s == NULL || ECDSA_SIG_set0(native, r, s) != 1) {
        // Ownership passes to the signature object only on success.
        if (r != NULL) {
            BN_free(r);
        }
        if (s != NULL) {
            BN_free(s);
        }
        return false;
    }
    return true;
#else
    return BN_bin2bn(sig.R(), (int)ECDSA_SCALAR_SIZE, native->r) != NULL &&
           BN_bin2bn(sig.S(), (int)ECDSA_SCALAR_SIZE, native->s) != NULL;
#endif
}

// Copies the two scalars out of a library signature object.
bool ReadNativeSignature(const ECDSA_SIG* native, CEcdsaSignature& sig) {
    const BIGNUM* r = NULL;
    const BIGNUM* s = NULL;
#if OPENSSL_VERSION_NUMBER >= 0x10100000L
    ECDSA_SIG_get0(native, &r, &s);
#else
    r = native->r;
    s = native->s;
#endif
    unsigned char rBytes[ECDSA_SCALAR_SIZE];
    unsigned char sBytes[ECDSA_SCALAR_SIZE];
    if (!BnToScalar(r, rBytes) || !BnToScalar(s, sBytes)) {
        return false;
    }
    sig.Set(rBytes, sBytes);
    return true;
}

// Public key recovery. A signature (r, s) over the hash e was made with a
// nonce point R whose X coordinate is r modulo the group order; the key is
// Q = r^-1 * (s*R - e*G). recId selects which of the up to four candidate
// points R is meant. Returns false without a journal entry when the
// candidate does not exist, because callers probe all four.
bool RecoverPubKey(const unsigned char* hash32, const CEcdsaSignature& sig, int recId,
                   unsigned char* pubkey33) {
    CGroupHolder group;
    CBnCtxHolder ctx;
    if (group.Get() == NULL || ctx.Get() == NULL) {
        return LogError("EcdsaRecover: cannot set up the curve");
    }
    BIGNUM* order = BN_CTX_get(ctx.Get());
    BIGNUM* field = BN_CTX_get(ctx.Get());
    BIGNUM* x = BN_CTX_get(ctx.Get());
    BIGNUM* r = BN_CTX_get(ctx.Get());
    BIGNUM* s = BN_CTX_get(ctx.Get());
    BIGNUM* e = BN_CTX_get(ctx.Get());
    BIGNUM* rInverse = BN_CTX_get(ctx.Get());
    BIGNUM* zero = BN_CTX_get(ctx.Get());
    BIGNUM* generatorFactor = BN_CTX_get(ctx.Get());
    BIGNUM* pointFactor = BN_CTX_get(ctx.Get());
    // BN_CTX_get returns null for every request after the first failure.
    if (pointFactor == NULL) {
        return LogError("EcdsaRecover: out of memory");
    }
    if (EC_GROUP_get_order(group.Get(), order, ctx.Get()) != 1 ||
        EC_GROUP_get_curve_GFp(group.Get(), field, NULL, NULL, ctx.Get()) != 1) {
        return LogError("EcdsaRecover: cannot read the curve parameters");
    }
    if (BN_bin2bn(sig.R(), (int)ECDSA_SCALAR_SIZE, r) == NULL ||
        BN_bin2bn(sig.S(), (int)ECDSA_SCALAR_SIZE, s) == NULL ||
        BN_bin2bn(hash32, (int)EC_HASH_SIZE, e) == NULL) {
        return LogError("EcdsaRecover: out of memory");
    }

    // X coordinate of the nonce point: r, or r + order when the coordinate
    // was reduced on signing. It must be a field element.
    if (BN_copy(x, r) == NULL) {
        return LogError("EcdsaRecover: out of memory");
    }
    if ((recId >> REC_ID_OVERFLOW_SHIFT) != 0) {
        if (BN_add(x, x, order) != 1) {
            return LogError("EcdsaRecover: out of memory");
        }
    }
    if (BN_cmp(x, field) >= 0) {
        return false;
    }

    // Decompress R with the requested parity; fails when X is not the
    // coordinate of any curve point.
    CPointHolder noncePoint(group.Get());
    CPointHolder check(group.Get());
    CPointHolder result(group.Get());
    if (noncePoint.Get() == NULL || check.Get() == NULL || result.Get() == NULL) {
        return LogError("EcdsaRecover: out of memory");
    }
    if (EC_POINT_set_compressed_coordinates_GFp(group.Get(), noncePoint.Get(), x,
                                                recId & REC_ID_PARITY_MASK, ctx.Get()) != 1) {
        return false;
    }

    // R must belong to the group generated by G: order * R is the point at
    // infinity.
    if (EC_POINT_mul(group.Get(), check.Get(), NULL, noncePoint.Get(), order, ctx.Get()) != 1) {
        return LogError("EcdsaRecover: point multiplication failed");
    }
    if (EC_POINT_is_at_infinity(group.Get(), check.Get()) != 1) {
        return false;
    }

    // Q = (-e * r^-1) * G + (s * r^-1) * R, all scalars modulo the order.
    BN_zero(zero);
    if (BN_mod_inverse(rInverse, r, order, ctx.Get()) == NULL) {
        return false;
    }
    if (BN_mod_sub(generatorFactor, zero, e, order, ctx.Get()) != 1 ||
        BN_mod_mul(generatorFactor, generatorFactor, rInverse, order, ctx.Get()) != 1 ||
        BN_mod_mul(pointFactor, s, rInverse, order, ctx.Get()) != 1) {
        return LogError("EcdsaRecover: scalar arithmetic failed");
    }
    if (EC_POINT_mul(group.Get(), result.Get(), generatorFactor, noncePoint.Get(), pointFactor,
                     ctx.Get()) != 1) {
        return LogError("EcdsaRecover: point multiplication failed");
    }
    if (EC_POINT_is_at_infinity(group.Get(), result.Get()) == 1) {
        return false;
    }
    if (!PointToPubKey(group.Get(), result.Get(), ctx.Get(), pubkey33)) {
        return LogError("EcdsaRecover: cannot encode the recovered key");
    }
    return true;
}

} // namespace

bool EcdsaSecretValid(const unsigned char* secret32) {
    if (secret32 == NULL || EcdsaScalarIsZero(secret32)) {
        return false;
    }
    return EcdsaScalarCompare(secret32, ECDSA_GROUP_ORDER) < 0;
}

bool EcdsaDerivePubKey(const unsigned char* secret32, unsigned char* pubkey33) {
    if (pubkey33 == NULL || !EcdsaSecretValid(secret32)) {
        return LogError("EcdsaDerivePubKey: the secret is not a valid scalar");
    }
    CGroupHolder group;
    CBnCtxHolder ctx;
    CSecretBnHolder secret(secret32, ECDSA_SCALAR_SIZE);
    CPointHolder point(group.Get());
    if (group.Get() == NULL || ctx.Get() == NULL || secret.Get() == NULL || point.Get() == NULL) {
        return LogError("EcdsaDerivePubKey: cannot set up the curve");
    }
    // public point = secret * G
    if (EC_POINT_mul(group.Get(), point.Get(), secret.Get(), NULL, NULL, ctx.Get()) != 1) {
        return LogError("EcdsaDerivePubKey: point multiplication failed");
    }
    if (!PointToPubKey(group.Get(), point.Get(), ctx.Get(), pubkey33)) {
        return LogError("EcdsaDerivePubKey: cannot encode the public key");
    }
    return true;
}

bool EcdsaPubKeyValid(const unsigned char* pubkey33) {
    if (pubkey33 == NULL || !PubKeyPrefixValid(pubkey33)) {
        return false;
    }
    CGroupHolder group;
    CBnCtxHolder ctx;
    CPointHolder point(group.Get());
    if (group.Get() == NULL || ctx.Get() == NULL || point.Get() == NULL) {
        return LogError("EcdsaPubKeyValid: cannot set up the curve");
    }
    // Decoding solves the curve equation for Y and fails when X has no
    // matching point.
    if (EC_POINT_oct2point(group.Get(), point.Get(), pubkey33, EC_PUBKEY_SIZE, ctx.Get()) != 1) {
        return false;
    }
    if (EC_POINT_is_at_infinity(group.Get(), point.Get()) == 1) {
        return false;
    }
    return EC_POINT_is_on_curve(group.Get(), point.Get(), ctx.Get()) == 1;
}

bool EcdsaSign(const unsigned char* secret32, const unsigned char* hash32,
               CEcdsaSignature& sig, int* recId) {
    sig.SetNull();
    if (hash32 == NULL || !EcdsaSecretValid(secret32)) {
        return LogError("EcdsaSign: the secret is not a valid scalar");
    }
    CEcKeyHolder key;
    CBnCtxHolder ctx;
    CSecretBnHolder secret(secret32, ECDSA_SCALAR_SIZE);
    if (key.Get() == NULL || ctx.Get() == NULL || secret.Get() == NULL) {
        return LogError("EcdsaSign: cannot set up the key");
    }
    const EC_GROUP* group = EC_KEY_get0_group(key.Get());
    CPointHolder point(group);
    if (group == NULL || point.Get() == NULL) {
        return LogError("EcdsaSign: cannot set up the curve");
    }
    // The key object gets both halves; some library versions refuse to
    // sign with a key that has no public point.
    unsigned char pubkey[EC_PUBKEY_SIZE];
    if (EC_POINT_mul(group, point.Get(), secret.Get(), NULL, NULL, ctx.Get()) != 1 ||
        EC_KEY_set_private_key(key.Get(), secret.Get()) != 1 ||
        EC_KEY_set_public_key(key.Get(), point.Get()) != 1 ||
        !PointToPubKey(group, point.Get(), ctx.Get(), pubkey)) {
        return LogError("EcdsaSign: cannot load the key");
    }

    CEcdsaSigHolder native(ECDSA_do_sign(hash32, (int)EC_HASH_SIZE, key.Get()));
    if (native.Get() == NULL) {
        return LogError("EcdsaSign: signing failed");
    }
    if (!ReadNativeSignature(native.Get(), sig)) {
        sig.SetNull();
        return LogError("EcdsaSign: the signature has an unexpected size");
    }
    // Of the two equivalent S values only the lower one is accepted by the
    // network rules.
    sig.Normalize();

    if (recId != NULL) {
        // The identifier is the candidate whose recovered key is ours. It is
        // searched after normalisation, since negating S flips the parity.
        int found = -1;
        for (int candidate = 0; candidate < REC_ID_COUNT && found < 0; ++candidate) {
            unsigned char recovered[EC_PUBKEY_SIZE];
            if (RecoverPubKey(hash32, sig, candidate, recovered) &&
                memcmp(recovered, pubkey, EC_PUBKEY_SIZE) == 0) {
                found = candidate;
            }
        }
        if (found < 0) {
            sig.SetNull();
            return LogError("EcdsaSign: no recovery identifier matches the key");
        }
        *recId = found;
    }
    return true;
}

bool EcdsaVerify(const unsigned char* pubkey33, const unsigned char* hash32,
                 const CEcdsaSignature& sig) {
    if (pubkey33 == NULL || hash32 == NULL || !PubKeyPrefixValid(pubkey33)) {
        return false;
    }
    if (!SignatureScalarsValid(sig)) {
        return false;
    }
    CEcKeyHolder key;
    CBnCtxHolder ctx;
    if (key.Get() == NULL || ctx.Get() == NULL) {
        return LogError("EcdsaVerify: cannot set up the key");
    }
    const EC_GROUP* group = EC_KEY_get0_group(key.Get());
    CPointHolder point(group);
    if (group == NULL || point.Get() == NULL) {
        return LogError("EcdsaVerify: cannot set up the curve");
    }
    if (EC_POINT_oct2point(group, point.Get(), pubkey33, EC_PUBKEY_SIZE, ctx.Get()) != 1) {
        return false;
    }
    if (EC_KEY_set_public_key(key.Get(), point.Get()) != 1) {
        return LogError("EcdsaVerify: cannot load the public key");
    }

    CEcdsaSigHolder native(ECDSA_SIG_new());
    if (native.Get() == NULL || !FillNativeSignature(native.Get(), sig)) {
        return LogError("EcdsaVerify: out of memory");
    }
    // The library returns 1 for a valid signature, 0 for an invalid one and
    // -1 on an internal failure; only 1 counts.
    return ECDSA_do_verify(hash32, (int)EC_HASH_SIZE, native.Get(), key.Get()) == 1;
}

bool EcdsaRecover(const unsigned char* hash32, const CEcdsaSignature& sig,
                  int recId, unsigned char* pubkey33) {
    if (hash32 == NULL || pubkey33 == NULL) {
        return false;
    }
    if (recId < 0 || recId >= REC_ID_COUNT) {
        return false;
    }
    if (!SignatureScalarsValid(sig)) {
        return false;
    }
    return RecoverPubKey(hash32, sig, recId, pubkey33);
}
// clean up key pool refill in the RPC path
// trim tx relay filter for older peers
// drop RPC error codes under load
// refactor lock ordering in net during reindex
