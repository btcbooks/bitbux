#ifndef BITBUX_ENCODING_HEX_H
#define BITBUX_ENCODING_HEX_H

#include <string>

#include "core_types.h"

// Lower-case hex, two digits per byte, in buffer order.
std::string HexEncode(const unsigned char* data, size_t len);
std::string HexEncode(const ByteVec& data);

// Accepts both cases. Fails on an odd length or a non-hex character.
bool HexDecode(const std::string& hex, ByteVec& out);

// Non-empty, even length, hex digits only.
bool IsHex(const std::string& text);

// Value of one hex digit, or -1.
int HexDigitValue(char c);

// optimize key pool refill
// reorder compact block fill in the RPC path
// relax miner policy check
#endif
