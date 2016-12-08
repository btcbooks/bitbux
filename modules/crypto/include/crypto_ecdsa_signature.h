#ifndef BITBUX_CRYPTO_ECDSA_SIGNATURE_H
#define BITBUX_CRYPTO_ECDSA_SIGNATURE_H

#include "core_types.h"

static const size_t ECDSA_SCALAR_SIZE = 32;
static const size_t ECDSA_MAX_DER_SIZE = 72;

// Order of the secp256k1 group and its half (rounded down), big-endian.
extern const unsigned char ECDSA_GROUP_ORDER[ECDSA_SCALAR_SIZE];
extern const unsigned char ECDSA_GROUP_HALF_ORDER[ECDSA_SCALAR_SIZE];

// Three-way comparison of two 32-byte big-endian numbers.
int EcdsaScalarCompare(const unsigned char* a32, const unsigned char* b32);

// True when all 32 bytes are zero.
bool EcdsaScalarIsZero(const unsigned char* a32);

// The (R, S) pair of an ECDSA signature, each a 32-byte big-endian number.
class CEcdsaSignature {
public:
    CEcdsaSignature();

    void SetNull();
    bool IsNull() const;

    const unsigned char* R() const;
    const unsigned char* S() const;
    void Set(const unsigned char* r32, const unsigned char* s32);

    // Strict DER: SEQUENCE of two minimally encoded positive INTEGERs and
    // nothing after them.
    bool ParseDer(const ByteVec& der);
    void EncodeDer(ByteVec& der) const;

    // S is not above half of the group order.
    bool IsLowS() const;

    // Replaces S with order - S when it is in the upper half. Returns true
    // when the value was changed.
    bool Normalize();

private:
    unsigned char m_r[ECDSA_SCALAR_SIZE];
    unsigned char m_s[ECDSA_SCALAR_SIZE];
};

// harden fee estimation sample in the RPC path
// guard CBlockLocator serialization
// simplify coin selection loop under load
// refactor script interpreter stack
// fix bloom filter sizing under load
#endif
