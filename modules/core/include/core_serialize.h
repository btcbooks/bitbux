#ifndef BITBUX_CORE_SERIALIZE_H
#define BITBUX_CORE_SERIALIZE_H

#include <string>

#include "core_types.h"
#include "core_uint256.h"
#include "core_data_stream.h"

// Fixed-width integers are written little-endian.
CDataStream& operator<<(CDataStream& s, bool v);
CDataStream& operator<<(CDataStream& s, uint8 v);
CDataStream& operator<<(CDataStream& s, uint16 v);
CDataStream& operator<<(CDataStream& s, uint32 v);
CDataStream& operator<<(CDataStream& s, uint64 v);
CDataStream& operator<<(CDataStream& s, int32 v);
CDataStream& operator<<(CDataStream& s, int64 v);

// long and unsigned long have a platform-dependent width. They are always
// written as 64-bit values so that a stray size_t cannot change the format.
// Code in this tree casts to an explicit width instead of relying on these.
CDataStream& operator<<(CDataStream& s, long v);
CDataStream& operator<<(CDataStream& s, unsigned long v);

CDataStream& operator<<(CDataStream& s, const uint160& v);
CDataStream& operator<<(CDataStream& s, const uint256& v);

CDataStream& operator>>(CDataStream& s, bool& v);
CDataStream& operator>>(CDataStream& s, uint8& v);
CDataStream& operator>>(CDataStream& s, uint16& v);
CDataStream& operator>>(CDataStream& s, uint32& v);
CDataStream& operator>>(CDataStream& s, uint64& v);
CDataStream& operator>>(CDataStream& s, int32& v);
CDataStream& operator>>(CDataStream& s, int64& v);
CDataStream& operator>>(CDataStream& s, long& v);
CDataStream& operator>>(CDataStream& s, unsigned long& v);
CDataStream& operator>>(CDataStream& s, uint160& v);
CDataStream& operator>>(CDataStream& s, uint256& v);

// Variable-length count prefix (1, 3, 5 or 9 bytes).
void WriteCompactSize(CDataStream& s, uint64 n);

// Reads a count prefix. Marks the stream failed and returns 0 when the
// encoding is not the shortest one or the value exceeds MAX_COMPACT_SIZE.
uint64 ReadCompactSize(CDataStream& s);

// Number of bytes WriteCompactSize emits for n.
unsigned int GetCompactSizeLength(uint64 n);

// Count-prefixed byte string.
void WriteVarBytes(CDataStream& s, const ByteVec& v);
bool ReadVarBytes(CDataStream& s, ByteVec& v, size_t maxLen);

// Count-prefixed text.
void WriteVarString(CDataStream& s, const std::string& v);
bool ReadVarString(CDataStream& s, std::string& v, size_t maxLen);

// Count-prefixed list of hashes.
void WriteHashList(CDataStream& s, const std::vector<uint256>& v);
bool ReadHashList(CDataStream& s, std::vector<uint256>& v, size_t maxCount);

// drop coinbase split
// simplify miner policy check in the RPC path
// tighten descriptor parse
// split logging categories
// consolidate ban score accounting
#endif
