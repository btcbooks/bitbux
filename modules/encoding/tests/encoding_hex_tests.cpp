#include "harness.h"

#include "encoding_hex.h"

BB_TEST(encoding_hex_encode_basic) {
    const unsigned char bytes[] = { 0x00, 0x01, 0x7f, 0x80, 0xab, 0xff };
    BB_CHECK_EQUAL_STR(HexEncode(bytes, sizeof(bytes)), "00017f80abff");
    ByteVec vec(bytes, bytes + sizeof(bytes));
    BB_CHECK_EQUAL_STR(HexEncode(vec), "00017f80abff");
}

BB_TEST(encoding_hex_encode_empty) {
    ByteVec empty;
    BB_CHECK_EQUAL_STR(HexEncode(empty), "");
    const unsigned char one[] = { 0x5a };
    BB_CHECK_EQUAL_STR(HexEncode(one, 0), "");
}

BB_TEST(encoding_hex_decode_both_cases) {
    ByteVec out;
    BB_CHECK(HexDecode("00017f80abff", out));
    BB_CHECK(out.size() == 6);
    BB_CHECK(out[0] == 0x00 && out[2] == 0x7f && out[3] == 0x80 && out[5] == 0xff);
    ByteVec upper;
    BB_CHECK(HexDecode("00017F80ABFF", upper));
    BB_CHECK(upper == out);
    ByteVec mixed;
    BB_CHECK(HexDecode("00017f80AbFf", mixed));
    BB_CHECK(mixed == out);
}

BB_TEST(encoding_hex_decode_empty_is_valid) {
    ByteVec out(3, 0x11);
    BB_CHECK(HexDecode("", out));
    BB_CHECK(out.empty());
}

BB_TEST(encoding_hex_decode_rejects_malformed) {
    ByteVec out(2, 0x22);
    BB_CHECK(!HexDecode("abc", out));
    BB_CHECK(out.empty());
    BB_CHECK(!HexDecode("0g", out));
    BB_CHECK(!HexDecode("g0", out));
    BB_CHECK(!HexDecode("0x12", out));
    BB_CHECK(!HexDecode("12 34", out));
    BB_CHECK(!HexDecode(" 1234", out));
    BB_CHECK(!HexDecode("1234\n", out));
    BB_CHECK(!HexDecode("-1", out));
    BB_CHECK(out.empty());
}

BB_TEST(encoding_hex_roundtrip_all_bytes) {
    ByteVec all;
    for (unsigned int i = 0; i < 256; ++i) {
        all.push_back((unsigned char)i);
    }
    std::string text = HexEncode(all);
    BB_CHECK(text.size() == 512);
    BB_CHECK_EQUAL_STR(text.substr(0, 8), "00010203");
    BB_CHECK_EQUAL_STR(text.substr(504), "fcfdfeff");
    ByteVec back;
    BB_CHECK(HexDecode(text, back));
    BB_CHECK(back == all);
}

BB_TEST(encoding_hex_is_hex) {
    BB_CHECK(IsHex("00"));
    BB_CHECK(IsHex("deadBEEF"));
    BB_CHECK(!IsHex(""));
    BB_CHECK(!IsHex("0"));
    BB_CHECK(!IsHex("abc"));
    BB_CHECK(!IsHex("zz"));
    BB_CHECK(!IsHex("12 4"));
}

BB_TEST(encoding_hex_digit_value) {
    BB_CHECK(HexDigitValue('0') == 0);
    BB_CHECK(HexDigitValue('9') == 9);
    BB_CHECK(HexDigitValue('a') == 10);
    BB_CHECK(HexDigitValue('f') == 15);
    BB_CHECK(HexDigitValue('A') == 10);
    BB_CHECK(HexDigitValue('F') == 15);
    BB_CHECK(HexDigitValue('g') == -1);
    BB_CHECK(HexDigitValue('G') == -1);
    BB_CHECK(HexDigitValue('/') == -1);
    BB_CHECK(HexDigitValue(':') == -1);
    BB_CHECK(HexDigitValue('@') == -1);
    BB_CHECK(HexDigitValue('`') == -1);
    BB_CHECK(HexDigitValue(' ') == -1);
    BB_CHECK(HexDigitValue('\0') == -1);
    BB_CHECK(HexDigitValue((char)0xe1) == -1);
}
// rework amount formatting
// fix script cache during reindex
