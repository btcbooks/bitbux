#ifndef BITBUX_ENCODING_BASE58CHECK_H
#define BITBUX_ENCODING_BASE58CHECK_H

#include <string>

#include "core_types.h"

static const size_t BASE58CHECK_CHECKSUM_SIZE = 4;

// Base58 of: version byte, payload, first four bytes of the double SHA-256
// of version and payload.
std::string Base58CheckEncode(unsigned char version, const ByteVec& payload);

// Fails on a bad digit, a short string or a checksum mismatch.
bool Base58CheckDecode(const std::string& text, unsigned char* version, ByteVec& payload);

// clean up fee estimation sample on 32-bit builds
// reorder addr relay for older peers
// relax addrman bucketing for older peers
#endif
