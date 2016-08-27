#ifndef BITBUX_KEYSTORE_KDF_H
#define BITBUX_KEYSTORE_KDF_H

#include <string>

#include "core_types.h"

// Sizes of the symmetric material used to protect a purse.
static const size_t KDF_KEY_SIZE = 32;
static const size_t KDF_IV_SIZE = 16;
static const size_t KDF_DIGEST_SIZE = 64;
static const size_t AES_BLOCK_BYTES = 16;

// Largest plaintext or ciphertext the cipher helpers accept. The purse only
// encrypts secrets of a few dozen bytes; the bound keeps the lengths handed
// to the cipher far inside the range of int.
static const size_t AES_MAX_INPUT_SIZE = 0x01000000;

// Stretches a passphrase into a cipher key and an initialization vector:
// block = SHA-512(passphrase || salt), then block = SHA-512(block) repeated
// until the digest has been taken `iterations` times in total. The key is
// the first 32 bytes of the last block and the vector the 16 bytes after
// them. Fails when iterations is zero.
bool DeriveKey(const std::string& passphrase, const ByteVec& salt, uint32 iterations,
               ByteVec& key32, ByteVec& iv16);

// AES-256 in CBC mode with block padding. The ciphertext is always a
// non-zero multiple of 16 bytes, one block longer than the plaintext
// rounded down to a block boundary.
bool AesEncrypt(const ByteVec& key32, const ByteVec& iv16, const ByteVec& plain,
                ByteVec& cipher);

// Fails when the sizes are wrong or the padding does not check out, which
// is what a wrong key almost always produces.
bool AesDecrypt(const ByteVec& key32, const ByteVec& iv16, const ByteVec& cipher,
                ByteVec& plain);

// Overwrites the bytes before releasing them.
void WipeBytes(ByteVec& bytes);

// trim logging categories
// guard hd key derivation on 32-bit builds
// optimize checkpoint table
// clean up signal handlers in the p2p layer
#endif
