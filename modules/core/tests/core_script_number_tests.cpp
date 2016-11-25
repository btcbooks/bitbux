#include "harness.h"

#include <limits.h>

#include <string>

#include "core_script_number.h"

namespace {

const int64 INT64_LOWEST = -9223372036854775807LL - 1;
const int64 INT64_HIGHEST = 9223372036854775807LL;

// Room for every value the decoder can represent.
const size_t WIDE_LIMIT = 8;

std::string BytesHex(const ByteVec& bytes) {
    const char digits[] = "0123456789abcdef";
    std::string hex;
    for (size_t i = 0; i < bytes.size(); ++i) {
        hex += digits[bytes[i] >> 4];
        hex += digits[bytes[i] & 0x0f];
    }
    return hex;
}

std::string Encoded(int64 value) {
    return BytesHex(CScriptNum(value).GetBytes());
}

ByteVec Bytes(const unsigned char* data, size_t len) {
    return ByteVec(data, data + len);
}

// True when the bytes decode, within the given limit, to the given value.
bool DecodesTo(const unsigned char* data, size_t len, size_t maxLen, int64 expected) {
    CScriptNum number(-777);
    if (!number.SetBytes(Bytes(data, len), maxLen)) {
        return false;
    }
    return number.GetInt64() == expected;
}

bool Rejected(const unsigned char* data, size_t len, size_t maxLen) {
    CScriptNum number;
    return !number.SetBytes(Bytes(data, len), maxLen);
}

} // namespace

BB_TEST(core_script_number_default_and_zero) {
    CScriptNum number;
    BB_CHECK(number.GetInt64() == 0);
    BB_CHECK(number.GetInt() == 0);
    BB_CHECK(number.GetBytes().empty());
    BB_CHECK(CScriptNum(0).GetBytes().empty());

    // The empty element is zero under any limit, even a limit of zero.
    CScriptNum decoded(5);
    BB_CHECK(decoded.SetBytes(ByteVec(), 0));
    BB_CHECK(decoded.GetInt64() == 0);
    BB_CHECK(decoded.SetBytes(ByteVec(), SCRIPT_NUMBER_MAX_LENGTH));
    BB_CHECK(decoded.GetInt64() == 0);
}

BB_TEST(core_script_number_encoding) {
    BB_CHECK_EQUAL_STR(Encoded(0), "");
    BB_CHECK_EQUAL_STR(Encoded(1), "01");
    BB_CHECK_EQUAL_STR(Encoded(-1), "81");
    BB_CHECK_EQUAL_STR(Encoded(16), "10");
    BB_CHECK_EQUAL_STR(Encoded(127), "7f");
    BB_CHECK_EQUAL_STR(Encoded(-127), "ff");
    // The top bit is the sign, so 128 needs a second byte.
    BB_CHECK_EQUAL_STR(Encoded(128), "8000");
    BB_CHECK_EQUAL_STR(Encoded(-128), "8080");
    BB_CHECK_EQUAL_STR(Encoded(255), "ff00");
    BB_CHECK_EQUAL_STR(Encoded(-255), "ff80");
    BB_CHECK_EQUAL_STR(Encoded(256), "0001");
    BB_CHECK_EQUAL_STR(Encoded(-256), "0081");
    BB_CHECK_EQUAL_STR(Encoded(32767), "ff7f");
    BB_CHECK_EQUAL_STR(Encoded(-32767), "ffff");
    BB_CHECK_EQUAL_STR(Encoded(32768), "008000");
    BB_CHECK_EQUAL_STR(Encoded(-32768), "008080");
    BB_CHECK_EQUAL_STR(Encoded(0x7fffffffLL), "ffffff7f");
    BB_CHECK_EQUAL_STR(Encoded(-0x7fffffffLL), "ffffffff");
    BB_CHECK_EQUAL_STR(Encoded(0x80000000LL), "0000008000");
    BB_CHECK_EQUAL_STR(Encoded(-0x80000000LL), "0000008080");
    BB_CHECK_EQUAL_STR(Encoded(INT64_HIGHEST), "ffffffffffffff7f");
    BB_CHECK_EQUAL_STR(Encoded(-INT64_HIGHEST), "ffffffffffffffff");
    // The smallest value has a magnitude of 2^63: a ninth byte for the sign.
    BB_CHECK_EQUAL_STR(Encoded(INT64_LOWEST), "000000000000008080");
}

BB_TEST(core_script_number_roundtrip) {
    const int64 values[] = { 0, 1, -1, 2, 16, 17, 127, -127, 128, -128, 129, 255, -255, 256,
                             -256, 32767, -32767, 32768, -32768, 65535, 65536, 8388607,
                             -8388607, 8388608, -8388608, 0x7fffffffLL, -0x7fffffffLL,
                             0x80000000LL, -0x80000000LL, 0xffffffffLL, 0x100000000LL,
                             INT64_HIGHEST - 1, INT64_HIGHEST, -INT64_HIGHEST };
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i) {
        ByteVec bytes = CScriptNum(values[i]).GetBytes();
        BB_CHECK(bytes.size() <= WIDE_LIMIT);
        CScriptNum decoded(-777);
        BB_CHECK(decoded.SetBytes(bytes, WIDE_LIMIT));
        BB_CHECK(decoded.GetInt64() == values[i]);
        // Encoding the decoded value gives the same bytes back.
        BB_CHECK(decoded.GetBytes() == bytes);
    }
}

BB_TEST(core_script_number_length_limit) {
    // Every value of up to 31 bits fits the interpreter limit of four bytes.
    BB_CHECK(CScriptNum(0x7fffffffLL).GetBytes().size() == SCRIPT_NUMBER_MAX_LENGTH);
    BB_CHECK(CScriptNum(-0x7fffffffLL).GetBytes().size() == SCRIPT_NUMBER_MAX_LENGTH);
    BB_CHECK(CScriptNum(0x80000000LL).GetBytes().size() == SCRIPT_NUMBER_MAX_LENGTH + 1);

    const unsigned char four[] = { 0xff, 0xff, 0xff, 0x7f };
    BB_CHECK(DecodesTo(four, sizeof(four), SCRIPT_NUMBER_MAX_LENGTH, 0x7fffffffLL));
    BB_CHECK(Rejected(four, sizeof(four), 3));

    const unsigned char five[] = { 0x00, 0x00, 0x00, 0x80, 0x00 };
    BB_CHECK(Rejected(five, sizeof(five), SCRIPT_NUMBER_MAX_LENGTH));
    BB_CHECK(DecodesTo(five, sizeof(five), 5, 0x80000000LL));

    const unsigned char one[] = { 0x05 };
    BB_CHECK(DecodesTo(one, sizeof(one), 1, 5));
    BB_CHECK(Rejected(one, sizeof(one), 0));

    // Nine bytes are beyond what the number type holds, whatever the limit.
    const unsigned char nine[] = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x80 };
    BB_CHECK(Rejected(nine, sizeof(nine), 16));
    const unsigned char eight[] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };
    BB_CHECK(DecodesTo(eight, sizeof(eight), 16, -INT64_HIGHEST));
}

BB_TEST(core_script_number_minimal_encoding) {
    // Zero is the empty element only.
    const unsigned char zero[] = { 0x00 };
    BB_CHECK(Rejected(zero, sizeof(zero), SCRIPT_NUMBER_MAX_LENGTH));
    const unsigned char negativeZero[] = { 0x80 };
    BB_CHECK(Rejected(negativeZero, sizeof(negativeZero), SCRIPT_NUMBER_MAX_LENGTH));
    const unsigned char twoZeros[] = { 0x00, 0x00 };
    BB_CHECK(Rejected(twoZeros, sizeof(twoZeros), SCRIPT_NUMBER_MAX_LENGTH));
    const unsigned char paddedNegativeZero[] = { 0x00, 0x80 };
    BB_CHECK(Rejected(paddedNegativeZero, sizeof(paddedNegativeZero), SCRIPT_NUMBER_MAX_LENGTH));

    // A padding byte that the value does not need.
    const unsigned char paddedOne[] = { 0x01, 0x00 };
    BB_CHECK(Rejected(paddedOne, sizeof(paddedOne), SCRIPT_NUMBER_MAX_LENGTH));
    const unsigned char paddedMinusOne[] = { 0x01, 0x80 };
    BB_CHECK(Rejected(paddedMinusOne, sizeof(paddedMinusOne), SCRIPT_NUMBER_MAX_LENGTH));
    const unsigned char padded127[] = { 0x7f, 0x00 };
    BB_CHECK(Rejected(padded127, sizeof(padded127), SCRIPT_NUMBER_MAX_LENGTH));
    const unsigned char paddedTwice[] = { 0xff, 0x00, 0x00 };
    BB_CHECK(Rejected(paddedTwice, sizeof(paddedTwice), SCRIPT_NUMBER_MAX_LENGTH));

    // The same extra byte is required when the byte below uses its top bit.
    const unsigned char plain128[] = { 0x80, 0x00 };
    BB_CHECK(DecodesTo(plain128, sizeof(plain128), SCRIPT_NUMBER_MAX_LENGTH, 128));
    const unsigned char minus128[] = { 0x80, 0x80 };
    BB_CHECK(DecodesTo(minus128, sizeof(minus128), SCRIPT_NUMBER_MAX_LENGTH, -128));
    const unsigned char plain255[] = { 0xff, 0x00 };
    BB_CHECK(DecodesTo(plain255, sizeof(plain255), SCRIPT_NUMBER_MAX_LENGTH, 255));
    const unsigned char minus255[] = { 0xff, 0x80 };
    BB_CHECK(DecodesTo(minus255, sizeof(minus255), SCRIPT_NUMBER_MAX_LENGTH, -255));

    const unsigned char minusOne[] = { 0x81 };
    BB_CHECK(DecodesTo(minusOne, sizeof(minusOne), SCRIPT_NUMBER_MAX_LENGTH, -1));
    const unsigned char plain256[] = { 0x00, 0x01 };
    BB_CHECK(DecodesTo(plain256, sizeof(plain256), SCRIPT_NUMBER_MAX_LENGTH, 256));
}

BB_TEST(core_script_number_failed_decode_keeps_value) {
    CScriptNum number(41);
    const unsigned char bad[] = { 0x00 };
    BB_CHECK(!number.SetBytes(Bytes(bad, sizeof(bad)), SCRIPT_NUMBER_MAX_LENGTH));
    BB_CHECK(number.GetInt64() == 41);
}

BB_TEST(core_script_number_int_clamp) {
    BB_CHECK(CScriptNum(0).GetInt() == 0);
    BB_CHECK(CScriptNum(12345).GetInt() == 12345);
    BB_CHECK(CScriptNum(-12345).GetInt() == -12345);
    BB_CHECK(CScriptNum((int64)INT_MAX).GetInt() == INT_MAX);
    BB_CHECK(CScriptNum((int64)INT_MIN).GetInt() == INT_MIN);
    // One past either end of the int range stays at the end.
    BB_CHECK(CScriptNum((int64)INT_MAX + 1).GetInt() == INT_MAX);
    BB_CHECK(CScriptNum((int64)INT_MIN - 1).GetInt() == INT_MIN);
    BB_CHECK(CScriptNum(INT64_HIGHEST).GetInt() == INT_MAX);
    BB_CHECK(CScriptNum(INT64_LOWEST).GetInt() == INT_MIN);
    BB_CHECK(CScriptNum(INT64_HIGHEST).GetInt64() == INT64_HIGHEST);
}
// clarify orphan block handling
// fix block index lookup during reindex
// tidy ECDSA nonce handling
// trim merkle branch build
