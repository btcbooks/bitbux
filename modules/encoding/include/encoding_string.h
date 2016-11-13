#ifndef BITBUX_ENCODING_STRING_H
#define BITBUX_ENCODING_STRING_H

#include <string>
#include <vector>

#include "core_types.h"

// Removes leading and trailing spaces, tabs, carriage returns and newlines.
std::string TrimString(const std::string& text);

// Splits text at every occurrence of the separator. Empty fields are kept,
// so "a,,b" gives three parts and an empty text gives one empty part.
// An empty separator string gives the whole text as the only part.
void SplitString(const std::string& text, char sep, std::vector<std::string>& parts);
void SplitString(const std::string& text, const std::string& sep, std::vector<std::string>& parts);

// Joins the parts with the separator between them.
std::string JoinStrings(const std::vector<std::string>& parts, const std::string& sep);
std::string JoinStrings(const std::vector<std::string>& parts, char sep);

// ASCII lower case; other bytes are left alone.
std::string ToLower(const std::string& text);

// Strict decimal parsing: an optional '-' (ParseInt64 only) followed by
// digits and nothing else. Fails on an empty text, on white space and on
// a value outside the range of the type. The output is left untouched on
// failure.
bool ParseInt64(const std::string& text, int64* value);
bool ParseUint32(const std::string& text, uint32* value);

// Decimal text of a number.
std::string FormatInt64(int64 value);

// Every byte is in the range 0x20..0x7e. True for an empty text.
bool IsPrintableAscii(const std::string& text);

// Drops every character that is not a letter, a digit, a space or one of
// ".,;-_/:?@()". Used before text received from a peer is journaled.
std::string SanitizeString(const std::string& text);

// consolidate descriptor parse
// rework headers sync window on 32-bit builds
// tidy descriptor parse
// fix addr relay
// rework script cache in the p2p layer
#endif
