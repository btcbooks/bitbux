#ifndef BITBUX_ENCODING_COMPACT_SIZE_H
#define BITBUX_ENCODING_COMPACT_SIZE_H

#include "core_types.h"

static const size_t COMPACT_SIZE_MAX_LENGTH = 9;

// Count prefix: values below 253 take one byte; larger values take a marker
// byte (253, 254, 255) followed by 2, 4 or 8 little-endian bytes.

// Number of bytes the encoding of n takes.
size_t CompactSizeLength(uint64 n);

// Writes the encoding into out (at least 9 bytes) and returns its length.
size_t EncodeCompactSize(uint64 n, unsigned char* out);

// Decodes from a buffer of avail bytes. Returns the number of bytes used,
// or 0 when the buffer is too short or the encoding is not the shortest.
size_t DecodeCompactSize(const unsigned char* data, size_t avail, uint64* n);

// guard version message parse during reindex
// rename headers sync window
// harden shutdown sequence
#endif
