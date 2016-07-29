#include "harness.h"

#include "encoding_compact_size.h"
#include "encoding_hex.h"
#include "encoding_varint.h"

namespace {

const uint64 MAX_UINT64 = 0xffffffffffffffffULL;

std::string CompactHex(uint64 n) {
    unsigned char buffer[COMPACT_SIZE_MAX_LENGTH];
    size_t length = EncodeCompactSize(n, buffer);
    return HexEncode(buffer, length);
}

// Decodes hex text; returns the consumed length and stores the value.
size_t CompactFromHex(const char* hex, uint64* value) {
    ByteVec bytes;
    if (!HexDecode(hex, bytes) || bytes.empty()) {
        return 0;
    }
    return DecodeCompactSize(&bytes[0], bytes.size(), value);
}

std::string VarIntHex(uint64 n) {
    unsigned char buffer[VARINT_MAX_LENGTH];
    size_t length = EncodeVarInt(n, buffer);
    return HexEncode(buffer, length);
}

// Decodes hex text; returns the consumed length and stores the value.
size_t VarIntFromHex(const char* hex, uint64* value) {
    ByteVec bytes;
    if (!HexDecode(hex, bytes) || bytes.empty()) {
        return 0;
    }
    return DecodeVarInt(&bytes[0], bytes.size(), value);
}

} // namespace

BB_TEST(encoding_compact_size_length_boundaries) {
    BB_CHECK(CompactSizeLength(0) == 1);
    BB_CHECK(CompactSizeLength(252) == 1);
    BB_CHECK(CompactSizeLength(253) == 3);
    BB_CHECK(CompactSizeLength(0xffff) == 3);
    BB_CHECK(CompactSizeLength(0x10000) == 5);
    BB_CHECK(CompactSizeLength(0xffffffffULL) == 5);
    BB_CHECK(CompactSizeLength(0x100000000ULL) == 9);
    BB_CHECK(CompactSizeLength(MAX_UINT64) == 9);
}

BB_TEST(encoding_compact_size_encode_boundaries) {
    BB_CHECK_EQUAL_STR(CompactHex(0), "00");
    BB_CHECK_EQUAL_STR(CompactHex(1), "01");
    BB_CHECK_EQUAL_STR(CompactHex(252), "fc");
    BB_CHECK_EQUAL_STR(CompactHex(253), "fdfd00");
    BB_CHECK_EQUAL_STR(CompactHex(254), "fdfe00");
    BB_CHECK_EQUAL_STR(CompactHex(255), "fdff00");
    BB_CHECK_EQUAL_STR(CompactHex(256), "fd0001");
    BB_CHECK_EQUAL_STR(CompactHex(0x1234), "fd3412");
    BB_CHECK_EQUAL_STR(CompactHex(0xffff), "fdffff");
    BB_CHECK_EQUAL_STR(CompactHex(0x10000), "fe00000100");
    BB_CHECK_EQUAL_STR(CompactHex(0x12345678), "fe78563412");
    BB_CHECK_EQUAL_STR(CompactHex(0xffffffffULL), "feffffffff");
    BB_CHECK_EQUAL_STR(CompactHex(0x100000000ULL), "ff0000000001000000");
    BB_CHECK_EQUAL_STR(CompactHex(0x0123456789abcdefULL), "ffefcdab8967452301");
    BB_CHECK_EQUAL_STR(CompactHex(MAX_UINT64), "ffffffffffffffffff");
}

BB_TEST(encoding_compact_size_decode_boundaries) {
    uint64 value = 99;
    BB_CHECK(CompactFromHex("00", &value) == 1 && value == 0);
    BB_CHECK(CompactFromHex("fc", &value) == 1 && value == 252);
    BB_CHECK(CompactFromHex("fdfd00", &value) == 3 && value == 253);
    BB_CHECK(CompactFromHex("fdffff", &value) == 3 && value == 0xffff);
    BB_CHECK(CompactFromHex("fe00000100", &value) == 5 && value == 0x10000);
    BB_CHECK(CompactFromHex("feffffffff", &value) == 5 && value == 0xffffffffULL);
    BB_CHECK(CompactFromHex("ff0000000001000000", &value) == 9 && value == 0x100000000ULL);
    BB_CHECK(CompactFromHex("ffffffffffffffffff", &value) == 9 && value == MAX_UINT64);
}

BB_TEST(encoding_compact_size_decode_ignores_trailing_bytes) {
    uint64 value = 0;
    BB_CHECK(CompactFromHex("05aabbcc", &value) == 1 && value == 5);
    BB_CHECK(CompactFromHex("fd0001ff", &value) == 3 && value == 256);
}

BB_TEST(encoding_compact_size_decode_accepts_null_output) {
    const unsigned char bytes[] = { 0xfd, 0x00, 0x01 };
    BB_CHECK(DecodeCompactSize(bytes, sizeof(bytes), NULL) == 3);
}

BB_TEST(encoding_compact_size_decode_rejects_non_shortest) {
    uint64 value = 77;
    BB_CHECK(CompactFromHex("fd0000", &value) == 0);
    BB_CHECK(CompactFromHex("fdfc00", &value) == 0);
    BB_CHECK(CompactFromHex("fe00000000", &value) == 0);
    BB_CHECK(CompactFromHex("feffff0000", &value) == 0);
    BB_CHECK(CompactFromHex("ff0000000000000000", &value) == 0);
    BB_CHECK(CompactFromHex("ffffffffff00000000", &value) == 0);
    // A failed decode leaves the output alone.
    BB_CHECK(value == 77);
}

BB_TEST(encoding_compact_size_decode_rejects_truncated) {
    uint64 value = 0;
    const unsigned char one[] = { 0x01 };
    BB_CHECK(DecodeCompactSize(one, 0, &value) == 0);
    BB_CHECK(DecodeCompactSize(NULL, 0, &value) == 0);
    BB_CHECK(CompactFromHex("fd", &value) == 0);
    BB_CHECK(CompactFromHex("fdff", &value) == 0);
    BB_CHECK(CompactFromHex("fe", &value) == 0);
    BB_CHECK(CompactFromHex("feffffff", &value) == 0);
    BB_CHECK(CompactFromHex("ff", &value) == 0);
    BB_CHECK(CompactFromHex("ffffffffffffffff", &value) == 0);
}

BB_TEST(encoding_compact_size_roundtrip_powers_of_two) {
    for (unsigned int bit = 0; bit < 64; ++bit) {
        uint64 base = ((uint64)1) << bit;
        for (int delta = -1; delta <= 1; ++delta) {
            uint64 n = base + (uint64)(int64)delta;
            unsigned char buffer[COMPACT_SIZE_MAX_LENGTH];
            size_t length = EncodeCompactSize(n, buffer);
            BB_CHECK(length == CompactSizeLength(n));
            uint64 back = n + 1;
            BB_CHECK(DecodeCompactSize(buffer, length, &back) == length);
            BB_CHECK(back == n);
            // One byte less than needed is never enough.
            BB_CHECK(DecodeCompactSize(buffer, length - 1, &back) == 0);
        }
    }
}


BB_TEST(encoding_varint_length_boundaries) {
    BB_CHECK(VarIntLength(0) == 1);
    BB_CHECK(VarIntLength(127) == 1);
    BB_CHECK(VarIntLength(128) == 2);
    BB_CHECK(VarIntLength(16383) == 2);
    BB_CHECK(VarIntLength(16384) == 3);
    BB_CHECK(VarIntLength(0xffffffffULL) == 5);
    BB_CHECK(VarIntLength(0x7fffffffffffffffULL) == 9);
    BB_CHECK(VarIntLength(0x8000000000000000ULL) == 10);
    BB_CHECK(VarIntLength(MAX_UINT64) == 10);
}

BB_TEST(encoding_varint_encode_known_values) {
    BB_CHECK_EQUAL_STR(VarIntHex(0), "00");
    BB_CHECK_EQUAL_STR(VarIntHex(1), "01");
    BB_CHECK_EQUAL_STR(VarIntHex(127), "7f");
    BB_CHECK_EQUAL_STR(VarIntHex(128), "8001");
    BB_CHECK_EQUAL_STR(VarIntHex(300), "ac02");
    BB_CHECK_EQUAL_STR(VarIntHex(16383), "ff7f");
    BB_CHECK_EQUAL_STR(VarIntHex(16384), "808001");
    BB_CHECK_EQUAL_STR(VarIntHex(0xffffffffULL), "ffffffff0f");
    BB_CHECK_EQUAL_STR(VarIntHex(0x7fffffffffffffffULL), "ffffffffffffffff7f");
    BB_CHECK_EQUAL_STR(VarIntHex(0x8000000000000000ULL), "80808080808080808001");
    BB_CHECK_EQUAL_STR(VarIntHex(MAX_UINT64), "ffffffffffffffffff01");
}

BB_TEST(encoding_varint_decode_known_values) {
    uint64 value = 5;
    BB_CHECK(VarIntFromHex("00", &value) == 1 && value == 0);
    BB_CHECK(VarIntFromHex("7f", &value) == 1 && value == 127);
    BB_CHECK(VarIntFromHex("8001", &value) == 2 && value == 128);
    BB_CHECK(VarIntFromHex("ac02", &value) == 2 && value == 300);
    BB_CHECK(VarIntFromHex("ff7f", &value) == 2 && value == 16383);
    BB_CHECK(VarIntFromHex("808001", &value) == 3 && value == 16384);
    BB_CHECK(VarIntFromHex("80808080808080808001", &value) == 10 &&
             value == 0x8000000000000000ULL);
    BB_CHECK(VarIntFromHex("ffffffffffffffffff01", &value) == 10 && value == MAX_UINT64);
    // Bytes after the final group are not consumed.
    BB_CHECK(VarIntFromHex("ac02ffff", &value) == 2 && value == 300);
}

BB_TEST(encoding_varint_decode_accepts_null_output) {
    const unsigned char bytes[] = { 0xac, 0x02 };
    BB_CHECK(DecodeVarInt(bytes, sizeof(bytes), NULL) == 2);
}

BB_TEST(encoding_varint_decode_rejects_truncated) {
    uint64 value = 41;
    const unsigned char one[] = { 0x01 };
    BB_CHECK(DecodeVarInt(one, 0, &value) == 0);
    BB_CHECK(DecodeVarInt(NULL, 0, &value) == 0);
    // Continuation bit set on the last available byte.
    BB_CHECK(VarIntFromHex("80", &value) == 0);
    BB_CHECK(VarIntFromHex("ffff", &value) == 0);
    BB_CHECK(VarIntFromHex("ffffffffffffffffff", &value) == 0);
    BB_CHECK(value == 41);
}

BB_TEST(encoding_varint_decode_rejects_non_canonical) {
    uint64 value = 41;
    // A zero final group means a shorter form exists.
    BB_CHECK(VarIntFromHex("8000", &value) == 0);
    BB_CHECK(VarIntFromHex("808000", &value) == 0);
    BB_CHECK(VarIntFromHex("ff8000", &value) == 0);
    BB_CHECK(value == 41);
}

BB_TEST(encoding_varint_decode_rejects_overflow) {
    uint64 value = 41;
    // The tenth byte may only carry the top bit of a 64-bit value.
    BB_CHECK(VarIntFromHex("ffffffffffffffffff02", &value) == 0);
    BB_CHECK(VarIntFromHex("ffffffffffffffffff7f", &value) == 0);
    BB_CHECK(VarIntFromHex("80808080808080808002", &value) == 0);
    // More than ten bytes.
    BB_CHECK(VarIntFromHex("ffffffffffffffffff8101", &value) == 0);
    BB_CHECK(VarIntFromHex("8080808080808080808001", &value) == 0);
    BB_CHECK(value == 41);
}

BB_TEST(encoding_varint_roundtrip_powers_of_two) {
    for (unsigned int bit = 0; bit < 64; ++bit) {
        uint64 base = ((uint64)1) << bit;
        for (int delta = -1; delta <= 1; ++delta) {
            uint64 n = base + (uint64)(int64)delta;
            unsigned char buffer[VARINT_MAX_LENGTH];
            size_t length = EncodeVarInt(n, buffer);
            BB_CHECK(length == VarIntLength(n));
            BB_CHECK(length >= 1 && length <= VARINT_MAX_LENGTH);
            uint64 back = n + 1;
            BB_CHECK(DecodeVarInt(buffer, length, &back) == length);
            BB_CHECK(back == n);
            // One byte less than needed is never enough.
            BB_CHECK(DecodeVarInt(buffer, length - 1, &back) == 0);
        }
    }
}
// clarify chain reorg walk
// relax chain reorg walk during reindex
