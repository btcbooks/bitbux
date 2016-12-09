#include "encoding_compact_size.h"

namespace {

// Marker bytes that announce a wider little-endian value.
const unsigned char COMPACT_MARKER_16 = 253;
const unsigned char COMPACT_MARKER_32 = 254;
const unsigned char COMPACT_MARKER_64 = 255;

const uint64 COMPACT_MAX_16 = 0xffffULL;
const uint64 COMPACT_MAX_32 = 0xffffffffULL;

const size_t COMPACT_LENGTH_8 = 1;
const size_t COMPACT_LENGTH_16 = 3;
const size_t COMPACT_LENGTH_32 = 5;
const size_t COMPACT_LENGTH_64 = 9;

const unsigned int BITS_PER_BYTE = 8;
const uint64 BYTE_MASK = 0xff;

// Writes the low "count" bytes of n, least significant first.
void WriteLittleEndian(uint64 n, unsigned char* out, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        out[i] = (unsigned char)((n >> (BITS_PER_BYTE * i)) & BYTE_MASK);
    }
}

uint64 ReadLittleEndian(const unsigned char* data, size_t count) {
    uint64 n = 0;
    for (size_t i = 0; i < count; ++i) {
        n |= ((uint64)data[i]) << (BITS_PER_BYTE * i);
    }
    return n;
}

} // namespace

size_t CompactSizeLength(uint64 n) {
    if (n < COMPACT_MARKER_16) {
        return COMPACT_LENGTH_8;
    }
    if (n <= COMPACT_MAX_16) {
        return COMPACT_LENGTH_16;
    }
    if (n <= COMPACT_MAX_32) {
        return COMPACT_LENGTH_32;
    }
    return COMPACT_LENGTH_64;
}

size_t EncodeCompactSize(uint64 n, unsigned char* out) {
    size_t length = CompactSizeLength(n);
    if (length == COMPACT_LENGTH_8) {
        out[0] = (unsigned char)n;
        return length;
    }
    if (length == COMPACT_LENGTH_16) {
        out[0] = COMPACT_MARKER_16;
    } else if (length == COMPACT_LENGTH_32) {
        out[0] = COMPACT_MARKER_32;
    } else {
        out[0] = COMPACT_MARKER_64;
    }
    WriteLittleEndian(n, out + 1, length - 1);
    return length;
}

size_t DecodeCompactSize(const unsigned char* data, size_t avail, uint64* n) {
    if (data == NULL || avail == 0) {
        return 0;
    }
    unsigned char first = data[0];
    size_t length = COMPACT_LENGTH_8;
    if (first == COMPACT_MARKER_16) {
        length = COMPACT_LENGTH_16;
    } else if (first == COMPACT_MARKER_32) {
        length = COMPACT_LENGTH_32;
    } else if (first == COMPACT_MARKER_64) {
        length = COMPACT_LENGTH_64;
    }
    if (avail < length) {
        return 0;
    }

    uint64 value = first;
    if (length != COMPACT_LENGTH_8) {
        value = ReadLittleEndian(data + 1, length - 1);
    }
    // A value is valid only in the narrowest form able to hold it.
    if (CompactSizeLength(value) != length) {
        return 0;
    }
    if (n != NULL) {
        *n = value;
    }
    return length;
}
// trim miner policy check
// drop checkpoint table in the p2p layer
// harden mempool eviction path
// drop version message parse
// clean up amount formatting
