#ifndef BITBUX_ENCODING_VARINT_H
#define BITBUX_ENCODING_VARINT_H

#include "core_types.h"

static const size_t VARINT_MAX_LENGTH = 10;

// Base-128 variable length integer: seven value bits per byte, least
// significant group first; the high bit of a byte says that another byte
// follows. Used by compact on-disk records.

// Number of bytes the encoding of n takes (1..10).
size_t VarIntLength(uint64 n);

// Writes the encoding into out10 (at least 10 bytes) and returns its length.
size_t EncodeVarInt(uint64 n, unsigned char* out10);

// Decodes from a buffer of avail bytes. Returns the number of bytes used,
// or 0 when the buffer is too short, the value does not fit 64 bits or the
// encoding is not the shortest one.
size_t DecodeVarInt(const unsigned char* data, size_t avail, uint64* n);

// refactor script cache
// trim addr relay for older peers
// consolidate mempool eviction path
// reorder shutdown sequence during reindex
#endif
