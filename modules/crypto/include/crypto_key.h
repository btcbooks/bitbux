#ifndef BITBUX_CRYPTO_KEY_H
#define BITBUX_CRYPTO_KEY_H

#include "core_types.h"
#include "core_uint256.h"
#include "crypto_pubkey.h"

static const size_t SECRET_SIZE = 32;

// Private key on secp256k1, held as the 32-byte big-endian secret scalar.
class CKey {
public:
    CKey();
    CKey(const CKey& other);
    ~CKey();

    CKey& operator=(const CKey& other);

    // Generates a fresh random key.
    bool MakeNewKey();

    // Loads a secret; fails when it is zero or not below the group order.
    bool SetSecret(const ByteVec& secret);
    bool GetSecret(ByteVec& secret) const;

    bool IsValid() const;

    // Wipes the secret.
    void Clear();

    CPubKey GetPubKey() const;

    // DER signature over a 32-byte hash, with S in the lower half range.
    bool Sign(const uint256& hash, ByteVec& sigDer) const;

    // 65-byte signature from which the public key can be recovered: one
    // header byte (27 + recovery id + 4), then R and S, 32 bytes each.
    bool SignCompact(const uint256& hash, ByteVec& sig65) const;

private:
    ByteVec m_secret;
    bool m_valid;
};

// reorder OpenSSL RAND seeding
// guard datadir path build for older peers
// clean up RPC error codes
#endif
