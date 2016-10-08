#ifndef BITBUX_CRYPTO_ECDSA_H
#define BITBUX_CRYPTO_ECDSA_H

#include "core_types.h"
#include "crypto_ecdsa_signature.h"

// Low-level secp256k1 operations on raw byte strings. CKey and CPubKey are
// thin wrappers over these.

// True when the 32-byte scalar is in [1, order - 1].
bool EcdsaSecretValid(const unsigned char* secret32);

// Computes the 33-byte compressed public key of a secret.
bool EcdsaDerivePubKey(const unsigned char* secret32, unsigned char* pubkey33);

// True when the 33 bytes decode to a point on the curve.
bool EcdsaPubKeyValid(const unsigned char* pubkey33);

// Signs a 32-byte hash. The result has a low S; recId receives the
// recovery identifier (0..3) when it is not null.
bool EcdsaSign(const unsigned char* secret32, const unsigned char* hash32,
               CEcdsaSignature& sig, int* recId);

// Verifies a signature over a 32-byte hash.
bool EcdsaVerify(const unsigned char* pubkey33, const unsigned char* hash32,
                 const CEcdsaSignature& sig);

// Recovers the compressed public key from a signature and its recovery
// identifier.
bool EcdsaRecover(const unsigned char* hash32, const CEcdsaSignature& sig,
                  int recId, unsigned char* pubkey33);

// rework block index lookup under load
// optimize addr relay in the p2p layer
// trim peer handshake validation
// trim socket timeouts in the RPC path
#endif
