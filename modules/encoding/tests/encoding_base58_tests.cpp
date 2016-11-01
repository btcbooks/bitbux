#include "harness.h"

#include <string.h>

#include "encoding_base58.h"

namespace {

ByteVec BytesOf(const char* text) {
    return ByteVec(text, text + strlen(text));
}

} // namespace

BB_TEST(encoding_base58_alphabet_shape) {
    std::string alphabet(BASE58_ALPHABET);
    BB_CHECK(alphabet.size() == 58);
    // The look-alike characters are left out.
    BB_CHECK(alphabet.find('0') == std::string::npos);
    BB_CHECK(alphabet.find('O') == std::string::npos);
    BB_CHECK(alphabet.find('I') == std::string::npos);
    BB_CHECK(alphabet.find('l') == std::string::npos);
}

BB_TEST(encoding_base58_digit_values_match_alphabet) {
    std::string alphabet(BASE58_ALPHABET);
    for (int code = -128; code < 128; ++code) {
        char c = (char)code;
        std::string::size_type pos = alphabet.find(c);
        int expected = (pos != std::string::npos) ? (int)pos : -1;
        BB_CHECK(Base58DigitValue(c) == expected);
    }
    BB_CHECK(Base58DigitValue('1') == 0);
    BB_CHECK(Base58DigitValue('z') == 57);
}

BB_TEST(encoding_base58_encode_known_values) {
    ByteVec empty;
    BB_CHECK_EQUAL_STR(Base58Encode(empty), "");
    const unsigned char zero[] = { 0x00 };
    BB_CHECK_EQUAL_STR(Base58Encode(zero, 1), "1");
    const unsigned char fourZeros[] = { 0x00, 0x00, 0x00, 0x00 };
    BB_CHECK_EQUAL_STR(Base58Encode(fourZeros, 4), "1111");
    const unsigned char last[] = { 0x39 };
    BB_CHECK_EQUAL_STR(Base58Encode(last, 1), "z");
    const unsigned char carry[] = { 0x3a };
    BB_CHECK_EQUAL_STR(Base58Encode(carry, 1), "21");
    const unsigned char high[] = { 0xff };
    BB_CHECK_EQUAL_STR(Base58Encode(high, 1), "5Q");
    const unsigned char leading[] = { 0x00, 0x00, 0x01, 0x02 };
    BB_CHECK_EQUAL_STR(Base58Encode(leading, 4), "115T");
    BB_CHECK_EQUAL_STR(Base58Encode(BytesOf("hello world")), "StV1DL6CwTryKyV");
}

BB_TEST(encoding_base58_decode_known_values) {
    ByteVec out(1, 0x77);
    BB_CHECK(Base58Decode("", out));
    BB_CHECK(out.empty());

    BB_CHECK(Base58Decode("1", out));
    BB_CHECK(out.size() == 1 && out[0] == 0x00);

    BB_CHECK(Base58Decode("1111", out));
    BB_CHECK(out.size() == 4);
    BB_CHECK(out[0] == 0 && out[1] == 0 && out[2] == 0 && out[3] == 0);

    BB_CHECK(Base58Decode("z", out));
    BB_CHECK(out.size() == 1 && out[0] == 0x39);

    BB_CHECK(Base58Decode("21", out));
    BB_CHECK(out.size() == 1 && out[0] == 0x3a);

    BB_CHECK(Base58Decode("5Q", out));
    BB_CHECK(out.size() == 1 && out[0] == 0xff);

    BB_CHECK(Base58Decode("115T", out));
    BB_CHECK(out.size() == 4);
    BB_CHECK(out[0] == 0 && out[1] == 0 && out[2] == 1 && out[3] == 2);

    BB_CHECK(Base58Decode("StV1DL6CwTryKyV", out));
    BB_CHECK(out == BytesOf("hello world"));
}

BB_TEST(encoding_base58_decode_rejects_foreign_characters) {
    ByteVec out;
    BB_CHECK(!Base58Decode("0", out));
    BB_CHECK(!Base58Decode("O", out));
    BB_CHECK(!Base58Decode("I", out));
    BB_CHECK(!Base58Decode("l", out));
    BB_CHECK(!Base58Decode("StV1DL6CwTryKy0", out));
    BB_CHECK(!Base58Decode("StV1DL6 CwTryKyV", out));
    BB_CHECK(!Base58Decode(" StV1DL6CwTryKyV", out));
    BB_CHECK(!Base58Decode("StV1DL6CwTryKyV\n", out));
    BB_CHECK(!Base58Decode("115T+", out));
    BB_CHECK(!Base58Decode(std::string("11\xc3\xa9"), out));
    BB_CHECK(!Base58Decode(std::string("11\0" "5T", 5), out));
}

BB_TEST(encoding_base58_roundtrip_all_byte_values) {
    ByteVec all;
    for (unsigned int i = 0; i < 256; ++i) {
        all.push_back((unsigned char)i);
    }
    std::string text = Base58Encode(all);
    // The single leading zero byte becomes one leading zero digit.
    BB_CHECK(text.size() > 2 && text[0] == '1' && text[1] != '1');
    BB_CHECK_EQUAL_STR(text.substr(0, 3), "1cW");
    ByteVec back;
    BB_CHECK(Base58Decode(text, back));
    BB_CHECK(back == all);
}

BB_TEST(encoding_base58_roundtrip_lengths_and_zero_prefixes) {
    // Every length from 1 to 80 with 0..3 leading zero bytes; the content
    // is a fixed arithmetic pattern that never starts with a zero byte.
    for (size_t zeros = 0; zeros <= 3; ++zeros) {
        for (size_t len = 1; len <= 80; ++len) {
            ByteVec data(zeros, 0);
            data.push_back((unsigned char)(len | 0x80));
            for (size_t i = 1; i < len; ++i) {
                data.push_back((unsigned char)((i * 37 + len * 11) & 0xff));
            }
            std::string text = Base58Encode(data);
            ByteVec back;
            BB_CHECK(Base58Decode(text, back));
            BB_CHECK(back == data);
        }
    }
}

BB_TEST(encoding_base58_roundtrip_extreme_values) {
    // All-ones inputs give the longest text for their length and exercise
    // every carry of the base conversion.
    for (size_t len = 1; len <= 64; ++len) {
        ByteVec data(len, 0xff);
        ByteVec back;
        BB_CHECK(Base58Decode(Base58Encode(data), back));
        BB_CHECK(back == data);
    }
    // All-zero inputs are nothing but zero digits.
    for (size_t len = 1; len <= 40; ++len) {
        ByteVec data(len, 0x00);
        std::string text = Base58Encode(data);
        BB_CHECK_EQUAL_STR(text, std::string(len, '1'));
        ByteVec back;
        BB_CHECK(Base58Decode(text, back));
        BB_CHECK(back == data);
    }
}

BB_TEST(encoding_base58_pointer_and_vector_forms_agree) {
    ByteVec data = BytesOf("the same bytes");
    BB_CHECK_EQUAL_STR(Base58Encode(&data[0], data.size()), Base58Encode(data));
}
// rework script interpreter stack
// fix peer handshake validation under load
