#include "harness.h"

#include <string.h>

#include "encoding_base64.h"

namespace {

std::string EncodeText(const char* text) {
    return Base64Encode((const unsigned char*)text, strlen(text));
}

// Decodes and returns the bytes as text; "<invalid>" on failure.
std::string DecodeText(const char* encoded) {
    ByteVec out;
    if (!Base64Decode(encoded, out)) {
        return "<invalid>";
    }
    return std::string(out.begin(), out.end());
}

bool Decodes(const char* encoded) {
    ByteVec out;
    return Base64Decode(encoded, out);
}

} // namespace

BB_TEST(encoding_base64_alphabet_shape) {
    std::string alphabet(BASE64_ALPHABET);
    BB_CHECK(alphabet.size() == 64);
    BB_CHECK(alphabet[0] == 'A' && alphabet[25] == 'Z');
    BB_CHECK(alphabet[26] == 'a' && alphabet[51] == 'z');
    BB_CHECK(alphabet[52] == '0' && alphabet[61] == '9');
    BB_CHECK(alphabet[62] == '+' && alphabet[63] == '/');
}

BB_TEST(encoding_base64_encode_padding_forms) {
    BB_CHECK_EQUAL_STR(EncodeText(""), "");
    BB_CHECK_EQUAL_STR(EncodeText("f"), "Zg==");
    BB_CHECK_EQUAL_STR(EncodeText("fo"), "Zm8=");
    BB_CHECK_EQUAL_STR(EncodeText("foo"), "Zm9v");
    BB_CHECK_EQUAL_STR(EncodeText("foob"), "Zm9vYg==");
    BB_CHECK_EQUAL_STR(EncodeText("fooba"), "Zm9vYmE=");
    BB_CHECK_EQUAL_STR(EncodeText("foobar"), "Zm9vYmFy");
}

BB_TEST(encoding_base64_encode_high_digits) {
    const unsigned char bytes[] = { 0xfb, 0xff };
    BB_CHECK_EQUAL_STR(Base64Encode(bytes, sizeof(bytes)), "+/8=");
    ByteVec empty;
    BB_CHECK_EQUAL_STR(Base64Encode(empty), "");
    ByteVec vec(bytes, bytes + sizeof(bytes));
    BB_CHECK_EQUAL_STR(Base64Encode(vec), "+/8=");
}

BB_TEST(encoding_base64_decode_padding_forms) {
    BB_CHECK_EQUAL_STR(DecodeText(""), "");
    BB_CHECK_EQUAL_STR(DecodeText("Zg=="), "f");
    BB_CHECK_EQUAL_STR(DecodeText("Zm8="), "fo");
    BB_CHECK_EQUAL_STR(DecodeText("Zm9v"), "foo");
    BB_CHECK_EQUAL_STR(DecodeText("Zm9vYg=="), "foob");
    BB_CHECK_EQUAL_STR(DecodeText("Zm9vYmE="), "fooba");
    BB_CHECK_EQUAL_STR(DecodeText("Zm9vYmFy"), "foobar");

    ByteVec out;
    BB_CHECK(Base64Decode("+/8=", out));
    BB_CHECK(out.size() == 2 && out[0] == 0xfb && out[1] == 0xff);
}

BB_TEST(encoding_base64_decode_rejects_bad_length) {
    BB_CHECK(!Decodes("Z"));
    BB_CHECK(!Decodes("Zg"));
    BB_CHECK(!Decodes("Zg="));
    BB_CHECK(!Decodes("Zm9vY"));
    BB_CHECK(!Decodes("Zm9vYmFyZ"));
}

BB_TEST(encoding_base64_decode_rejects_bad_padding) {
    BB_CHECK(!Decodes("===="));
    BB_CHECK(!Decodes("Z==="));
    BB_CHECK(!Decodes("=Zg="));
    BB_CHECK(!Decodes("Zg=g"));
    BB_CHECK(!Decodes("Z=g="));
    // Padding may only close the whole text, not an inner group.
    BB_CHECK(!Decodes("Zg==Zg=="));
    BB_CHECK(!Decodes("Zm8=Zm9v"));
}

BB_TEST(encoding_base64_decode_rejects_foreign_characters) {
    BB_CHECK(!Decodes("Zm9v\n"));
    BB_CHECK(!Decodes("Zm 9"));
    BB_CHECK(!Decodes("Zm9-"));
    BB_CHECK(!Decodes("Zm9_"));
    BB_CHECK(!Decodes("Zm9v Zm9v"));
    BB_CHECK(!Decodes("Zm9v\r\nZg=="));
    BB_CHECK(!Decodes("Zm9v\r\n\r\n"));
    ByteVec out(2, 0x31);
    BB_CHECK(!Base64Decode(std::string("Zm9\0", 4), out));
    BB_CHECK(out.empty());
}

BB_TEST(encoding_base64_decode_rejects_nonzero_unused_bits) {
    // "Zg==" is canonical; "Zh==" sets one of the four unused bits.
    BB_CHECK(Decodes("Zg=="));
    BB_CHECK(!Decodes("Zh=="));
    BB_CHECK(!Decodes("Zv=="));
    // "Zm8=" is canonical; "Zm9=" sets one of the two unused bits.
    BB_CHECK(Decodes("Zm8="));
    BB_CHECK(!Decodes("Zm9="));
}

BB_TEST(encoding_base64_roundtrip_all_lengths) {
    for (size_t len = 0; len <= 70; ++len) {
        ByteVec data;
        for (size_t i = 0; i < len; ++i) {
            data.push_back((unsigned char)((i * 151 + len * 3 + 7) & 0xff));
        }
        std::string text = Base64Encode(data);
        BB_CHECK(text.size() == (len + 2) / 3 * 4);
        ByteVec back(1, 0x01);
        BB_CHECK(Base64Decode(text, back));
        BB_CHECK(back == data);
    }
}

BB_TEST(encoding_base64_roundtrip_all_byte_values) {
    ByteVec all;
    for (unsigned int i = 0; i < 256; ++i) {
        all.push_back((unsigned char)i);
    }
    std::string text = Base64Encode(all);
    BB_CHECK(text.size() == 344);
    BB_CHECK_EQUAL_STR(text.substr(0, 16), "AAECAwQFBgcICQoL");
    BB_CHECK_EQUAL_STR(text.substr(332), "+fr7/P3+/w==");
    ByteVec back;
    BB_CHECK(Base64Decode(text, back));
    BB_CHECK(back == all);
}
// simplify signal handlers during reindex
