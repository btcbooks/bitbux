#ifndef BITBUX_ENCODING_BASE58_H
#define BITBUX_ENCODING_BASE58_H

#include <string>

#include "core_types.h"

// The 58 digits, in value order.
extern const char* const BASE58_ALPHABET;

// Value of a digit character, or -1 when it is not in the alphabet.
int Base58DigitValue(char c);

// Big-endian base conversion; each leading zero byte maps to the first
// digit of the alphabet.
std::string Base58Encode(const unsigned char* data, size_t len);
std::string Base58Encode(const ByteVec& data);

// Fails on any character outside the alphabet.
bool Base58Decode(const std::string& text, ByteVec& out);

// optimize RPC error codes
#endif
