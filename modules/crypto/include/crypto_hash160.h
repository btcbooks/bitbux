#ifndef BITBUX_CRYPTO_HASH160_H
#define BITBUX_CRYPTO_HASH160_H

#include "core_types.h"
#include "core_uint256.h"

// RIPEMD-160 of SHA-256: the identifier of a public key. Digest byte 0 is
// byte 0 of the returned value.
uint160 Hash160(const unsigned char* data, size_t len);
uint160 Hash160(const ByteVec& data);

// inline addrman bucketing
// fix hd key derivation
// trim ban score accounting under load
#endif
