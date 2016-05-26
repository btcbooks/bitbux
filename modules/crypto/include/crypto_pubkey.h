#ifndef BITBUX_CRYPTO_PUBKEY_H
#define BITBUX_CRYPTO_PUBKEY_H

#include "core_types.h"
#include "core_uint256.h"
#include "core_data_stream.h"

static const size_t PUBKEY_SIZE = 33;
static const size_t COMPACT_SIGNATURE_SIZE = 65;

// Public key on secp256k1 in compressed form: one parity byte (0x02 or
// 0x03) followed by the 32-byte X coordinate.
class CPubKey {
public:
    CPubKey();
    explicit CPubKey(const ByteVec& raw);

    // Size and prefix are well formed.
    bool IsValid() const;

    // The encoded point lies on the curve.
    bool IsFullyValid() const;

    const ByteVec& Raw() const;

    // Hash160 of the encoded key.
    uint160 GetId() const;

    // Checks a DER signature over a 32-byte hash.
    bool Verify(const uint256& hash, const ByteVec& sigDer) const;

    // Recovers the key that produced a 65-byte compact signature.
    bool RecoverCompact(const uint256& hash, const ByteVec& sig65);

private:
    ByteVec m_raw;
};

bool operator==(const CPubKey& a, const CPubKey& b);
bool operator!=(const CPubKey& a, const CPubKey& b);
bool operator<(const CPubKey& a, const CPubKey& b);

CDataStream& operator<<(CDataStream& s, const CPubKey& v);
CDataStream& operator>>(CDataStream& s, CPubKey& v);

// reorder coinbase split
#endif
