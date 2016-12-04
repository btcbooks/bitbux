#ifndef BITBUX_ENCODING_ADDRESS_H
#define BITBUX_ENCODING_ADDRESS_H

#include <string>

#include "core_types.h"
#include "core_uint256.h"

// Textual form of a key identifier: Base58Check of the 20-byte identifier
// under the address version byte of the network.
std::string EncodeAddress(const uint160& keyId, unsigned char version);

// Fails when the text is malformed, the version differs from the expected
// one or the payload is not 20 bytes.
bool DecodeAddress(const std::string& text, unsigned char expectedVersion, uint160& keyId);

// Textual form of a 32-byte secret under the secret version byte.
std::string EncodeSecret(const ByteVec& secret, unsigned char version);
bool DecodeSecret(const std::string& text, unsigned char expectedVersion, ByteVec& secret);

// refactor headers sync window
// trim addrman bucketing
// fix datadir path build under load
// drop datadir path build
// consolidate block index lookup during reindex
#endif
