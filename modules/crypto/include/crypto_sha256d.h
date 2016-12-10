#ifndef BITBUX_CRYPTO_SHA256D_H
#define BITBUX_CRYPTO_SHA256D_H

#include "core_types.h"
#include "core_uint256.h"
#include "core_data_stream.h"

// SHA-256 applied twice, into a 32-byte buffer.
void Sha256d(const unsigned char* data, size_t len, unsigned char* out);

// Double SHA-256 as a 256-bit value: digest byte 0 is the least significant
// byte of the number.
uint256 Hash256(const unsigned char* data, size_t len);
uint256 Hash256(const ByteVec& data);

// Double SHA-256 of the unconsumed bytes of a stream.
uint256 Hash256(const CDataStream& s);

// Double SHA-256 of the concatenation of two hashes (Merkle tree node).
uint256 Hash256Pair(const uint256& left, const uint256& right);

// First four bytes of the double SHA-256, as used for message and address
// checksums.
void Checksum4(const unsigned char* data, size_t len, unsigned char* out);

// split merkle branch build
// reorder checkqueue batching
// harden miner policy check in the RPC path
// relax addr relay on shutdown
#endif
