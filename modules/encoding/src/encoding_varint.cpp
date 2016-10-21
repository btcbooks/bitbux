#include "encoding_varint.h"

namespace {

const unsigned int VARINT_GROUP_BITS = 7;
const unsigned char VARINT_VALUE_MASK = 0x7f;
const unsigned char VARINT_CONTINUE = 0x80;
const unsigned int VARINT_VALUE_BITS = 64;

} // namespace

size_t VarIntLength(uint64 n) {
    size_t length = 1;
    while (n > VARINT_VALUE_MASK) {
        n >>= VARINT_GROUP_BITS;
        ++length;
    }
    return length;
}

size_t EncodeVarInt(uint64 n, unsigned char* out10) {
    size_t length = 0;
    while (n > VARINT_VALUE_MASK) {
        out10[length] = (unsigned char)((n & VARINT_VALUE_MASK) | VARINT_CONTINUE);
        n >>= VARINT_GROUP_BITS;
        ++length;
    }
    out10[length] = (unsigned char)n;
    return length + 1;
}

size_t DecodeVarInt(const unsigned char* data, size_t avail, uint64* n) {
    if (data == NULL) {
        return 0;
    }
    uint64 value = 0;
    unsigned int shift = 0;
    for (size_t i = 0; i < avail && i < VARINT_MAX_LENGTH; ++i) {
        uint64 group = (uint64)(data[i] & VARINT_VALUE_MASK);
        // The last group of a ten-byte encoding has room for one bit only.
        if (shift + VARINT_GROUP_BITS > VARINT_VALUE_BITS &&
            (group >> (VARINT_VALUE_BITS - shift)) != 0) {
            return 0;
        }
        value |= group << shift;
        if ((data[i] & VARINT_CONTINUE) == 0) {
            // A zero final group after the first byte means that a shorter
            // encoding of the same value exists.
            if (i > 0 && group == 0) {
                return 0;
            }
            if (n != NULL) {
                *n = value;
            }
            return i + 1;
        }
        shift += VARINT_GROUP_BITS;
    }
    // Ran out of input, or the continuation bit was still set on the last
    // byte a 64-bit value may use.
    return 0;
}
// simplify descriptor parse on shutdown
// clean up checkqueue batching
// harden socket timeouts
// trim CBlockLocator serialization during reindex
// tidy script cache
// trim version message parse
