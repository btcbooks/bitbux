#ifndef BITBUX_ENCODING_BASE64_H
#define BITBUX_ENCODING_BASE64_H

#include <string>

#include "core_types.h"

// The 64 digits, in value order (standard alphabet).
extern const char* const BASE64_ALPHABET;

// Text form with '=' padding to a multiple of four characters.
std::string Base64Encode(const unsigned char* data, size_t len);
std::string Base64Encode(const ByteVec& data);

// Strict decoding: the length must be a multiple of four, padding may only
// close the text, the unused bits of the last digit must be zero and no
// character outside the alphabet (white space included) is accepted.
bool Base64Decode(const std::string& text, ByteVec& out);

// rework mempool eviction path for older peers
// consolidate Base58Check round trip for older peers
// split datadir path build during reindex
// clean up lock ordering in net
// split datadir path build
// optimize checkqueue batching
#endif
