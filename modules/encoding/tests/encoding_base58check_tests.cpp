#include "harness.h"

#include <string.h>

#include "core_uint256.h"
#include "encoding_address.h"
#include "encoding_base58.h"
#include "encoding_base58check.h"

namespace {

const unsigned char VERSION_MAIN_ADDRESS = 25;
const unsigned char VERSION_REGNET_ADDRESS = 85;
const unsigned char VERSION_MAIN_SECRET = 153;
const unsigned char VERSION_REGNET_SECRET = 213;

// 20 bytes counting up from zero.
ByteVec CountingPayload() {
    ByteVec payload;
    for (unsigned char i = 0; i < 20; ++i) {
        payload.push_back(i);
    }
    return payload;
}

uint160 IdFromBytes(const ByteVec& bytes) {
    uint160 id;
    memcpy(id.begin(), &bytes[0], id.size());
    return id;
}

// Replaces one character with a different digit of the alphabet.
std::string Corrupt(const std::string& text, size_t pos) {
    std::string changed(text);
    changed[pos] = (changed[pos] == '2') ? '3' : '2';
    return changed;
}

} // namespace

BB_TEST(encoding_base58check_encode_reference_values) {
    BB_CHECK_EQUAL_STR(Base58CheckEncode(VERSION_MAIN_ADDRESS, CountingPayload()),
                       "B4T6pk2q5rdNmoYigB3PiZT5qJB6gZjQT4");
    BB_CHECK_EQUAL_STR(Base58CheckEncode(VERSION_REGNET_ADDRESS, CountingPayload()),
                       "bCjHuFv7ggRwqouv9M2Wp5nHbZdhKdPGhd");
    BB_CHECK_EQUAL_STR(Base58CheckEncode(VERSION_MAIN_ADDRESS, ByteVec(20, 0x00)),
                       "B4T5ciTCkWauSqVAcVKy88ofjcSasUkSYU");
    BB_CHECK_EQUAL_STR(Base58CheckEncode(VERSION_REGNET_ADDRESS, ByteVec(20, 0x00)),
                       "bCjGhELVMLPUWqrN5fK6Df8sVsuBWTKAVN");
    BB_CHECK_EQUAL_STR(Base58CheckEncode(VERSION_MAIN_ADDRESS, ByteVec(20, 0xff)),
                       "BTngbpkVTh3nGGdFdufHcG5TN7hXRi9hqj");
    BB_CHECK_EQUAL_STR(Base58CheckEncode(VERSION_REGNET_ADDRESS, ByteVec(20, 0xff)),
                       "bc4sgLdn4WrMLGzT75eQhnQf8PA84zEPMf");
}

BB_TEST(encoding_base58check_empty_payload) {
    ByteVec empty;
    BB_CHECK_EQUAL_STR(Base58CheckEncode(VERSION_MAIN_ADDRESS, empty), "3vSeQ2Y");
    // A zero version byte shows as a leading zero digit.
    BB_CHECK_EQUAL_STR(Base58CheckEncode(0, empty), "1Wh4bh");

    unsigned char version = 0xee;
    ByteVec payload(3, 0x01);
    BB_CHECK(Base58CheckDecode("3vSeQ2Y", &version, payload));
    BB_CHECK(version == VERSION_MAIN_ADDRESS);
    BB_CHECK(payload.empty());

    BB_CHECK(Base58CheckDecode("1Wh4bh", &version, payload));
    BB_CHECK(version == 0);
    BB_CHECK(payload.empty());
}

BB_TEST(encoding_base58check_decode_reference_values) {
    unsigned char version = 0;
    ByteVec payload;
    BB_CHECK(Base58CheckDecode("B4T6pk2q5rdNmoYigB3PiZT5qJB6gZjQT4", &version, payload));
    BB_CHECK(version == VERSION_MAIN_ADDRESS);
    BB_CHECK(payload == CountingPayload());

    BB_CHECK(Base58CheckDecode("bc4sgLdn4WrMLGzT75eQhnQf8PA84zEPMf", &version, payload));
    BB_CHECK(version == VERSION_REGNET_ADDRESS);
    BB_CHECK(payload == ByteVec(20, 0xff));

    // The version output is optional.
    BB_CHECK(Base58CheckDecode("5FDrxFT7xXe", NULL, payload));
    BB_CHECK(payload.size() == 3 && payload[0] == 'a' && payload[1] == 'b' && payload[2] == 'c');
}

BB_TEST(encoding_base58check_rejects_short_input) {
    unsigned char version = 0;
    ByteVec payload;
    BB_CHECK(!Base58CheckDecode("", &version, payload));
    // One to four decoded bytes cannot hold a version and a checksum.
    BB_CHECK(!Base58CheckDecode("1", &version, payload));
    BB_CHECK(!Base58CheckDecode("11", &version, payload));
    BB_CHECK(!Base58CheckDecode("111", &version, payload));
    BB_CHECK(!Base58CheckDecode("1111", &version, payload));
    BB_CHECK(!Base58CheckDecode("z", &version, payload));
    BB_CHECK(!Base58CheckDecode("115T", &version, payload));
    // Five bytes are long enough, but five zero bytes carry a wrong checksum.
    BB_CHECK(!Base58CheckDecode("11111", &version, payload));
    BB_CHECK(payload.empty());
}

BB_TEST(encoding_base58check_rejects_corruption) {
    const std::string good("B4T6pk2q5rdNmoYigB3PiZT5qJB6gZjQT4");
    unsigned char version = 0;
    ByteVec payload;
    for (size_t pos = 0; pos < good.size(); ++pos) {
        BB_CHECK(!Base58CheckDecode(Corrupt(good, pos), &version, payload));
    }
    BB_CHECK(!Base58CheckDecode(good + "1", &version, payload));
    BB_CHECK(!Base58CheckDecode(good.substr(0, good.size() - 1), &version, payload));
    BB_CHECK(!Base58CheckDecode(good.substr(1), &version, payload));
    BB_CHECK(!Base58CheckDecode("B4T6pk2q5rdNmoYigB3PiZT5qJB6gZjQT0", &version, payload));
    BB_CHECK(!Base58CheckDecode("B4T6pk2q5rdNmoYigB3PiZT5qJB6gZjQT4 ", &version, payload));
    // Plain Base58 text without a checksum.
    BB_CHECK(!Base58CheckDecode("StV1DL6CwTryKyV", &version, payload));
}

BB_TEST(encoding_base58check_roundtrip_all_versions) {
    for (unsigned int v = 0; v < 256; ++v) {
        ByteVec payload;
        for (unsigned int i = 0; i < (v % 40); ++i) {
            payload.push_back((unsigned char)((v + i * 7) & 0xff));
        }
        std::string text = Base58CheckEncode((unsigned char)v, payload);
        unsigned char version = (unsigned char)(v ^ 0xff);
        ByteVec back;
        BB_CHECK(Base58CheckDecode(text, &version, back));
        BB_CHECK(version == (unsigned char)v);
        BB_CHECK(back == payload);
    }
}

BB_TEST(encoding_address_encode_reference_values) {
    uint160 id = IdFromBytes(CountingPayload());
    BB_CHECK_EQUAL_STR(EncodeAddress(id, VERSION_MAIN_ADDRESS), "B4T6pk2q5rdNmoYigB3PiZT5qJB6gZjQT4");
    BB_CHECK_EQUAL_STR(EncodeAddress(id, VERSION_REGNET_ADDRESS), "bCjHuFv7ggRwqouv9M2Wp5nHbZdhKdPGhd");
    uint160 zero;
    BB_CHECK_EQUAL_STR(EncodeAddress(zero, VERSION_MAIN_ADDRESS), "B4T5ciTCkWauSqVAcVKy88ofjcSasUkSYU");
}

BB_TEST(encoding_address_prefix_letter_per_network) {
    // The version bytes were chosen so that the first character tells the
    // network apart for every possible identifier; the two extreme
    // identifiers bound the whole range.
    BB_CHECK(EncodeAddress(IdFromBytes(ByteVec(20, 0x00)), VERSION_MAIN_ADDRESS)[0] == 'B');
    BB_CHECK(EncodeAddress(IdFromBytes(ByteVec(20, 0xff)), VERSION_MAIN_ADDRESS)[0] == 'B');
    BB_CHECK(EncodeAddress(IdFromBytes(ByteVec(20, 0x00)), VERSION_REGNET_ADDRESS)[0] == 'b');
    BB_CHECK(EncodeAddress(IdFromBytes(ByteVec(20, 0xff)), VERSION_REGNET_ADDRESS)[0] == 'b');
}

BB_TEST(encoding_address_decode_roundtrip_and_version_check) {
    uint160 id = IdFromBytes(CountingPayload());
    uint160 back;
    BB_CHECK(DecodeAddress("B4T6pk2q5rdNmoYigB3PiZT5qJB6gZjQT4", VERSION_MAIN_ADDRESS, back));
    BB_CHECK(back == id);

    // An address of the other network is refused.
    uint160 other;
    BB_CHECK(!DecodeAddress("B4T6pk2q5rdNmoYigB3PiZT5qJB6gZjQT4", VERSION_REGNET_ADDRESS, other));
    BB_CHECK(!DecodeAddress("bCjHuFv7ggRwqouv9M2Wp5nHbZdhKdPGhd", VERSION_MAIN_ADDRESS, other));
    BB_CHECK(DecodeAddress("bCjHuFv7ggRwqouv9M2Wp5nHbZdhKdPGhd", VERSION_REGNET_ADDRESS, other));
    BB_CHECK(other == id);
}

BB_TEST(encoding_address_decode_rejects_malformed) {
    uint160 id;
    BB_CHECK(!DecodeAddress("", VERSION_MAIN_ADDRESS, id));
    BB_CHECK(!DecodeAddress("B", VERSION_MAIN_ADDRESS, id));
    BB_CHECK(!DecodeAddress("B4T6pk2q5rdNmoYigB3PiZT5qJB6gZjQT5", VERSION_MAIN_ADDRESS, id));
    BB_CHECK(!DecodeAddress("B4T6pk2q5rdNmoYigB3PiZT5qJB6gZjQTO", VERSION_MAIN_ADDRESS, id));

    // Valid checksum and version, but the payload is not 20 bytes long.
    BB_CHECK(!DecodeAddress("3vSeQ2Y", VERSION_MAIN_ADDRESS, id));
    BB_CHECK(!DecodeAddress("5FDrxFT7xXe", VERSION_MAIN_ADDRESS, id));
    BB_CHECK(!DecodeAddress(Base58CheckEncode(VERSION_MAIN_ADDRESS, ByteVec(19, 0x42)),
                            VERSION_MAIN_ADDRESS, id));
    BB_CHECK(!DecodeAddress(Base58CheckEncode(VERSION_MAIN_ADDRESS, ByteVec(21, 0x42)),
                            VERSION_MAIN_ADDRESS, id));
    BB_CHECK(DecodeAddress(Base58CheckEncode(VERSION_MAIN_ADDRESS, ByteVec(20, 0x42)),
                           VERSION_MAIN_ADDRESS, id));
    BB_CHECK(id == IdFromBytes(ByteVec(20, 0x42)));
}

BB_TEST(encoding_secret_reference_values) {
    ByteVec one(32, 0x00);
    one[31] = 0x01;
    BB_CHECK_EQUAL_STR(EncodeSecret(one, VERSION_MAIN_SECRET),
                       "68QtzUftP6UedWuuhgxsw4jV7TDsTjvyPnqUKvFA6G2LWKcvPjM");
    BB_CHECK_EQUAL_STR(EncodeSecret(one, VERSION_REGNET_SECRET),
                       "893ZaPboWd4EijnE6UCqAJhx4JAxTzVWc95vxuWwjaRc7gEQrNj");

    ByteVec back;
    BB_CHECK(DecodeSecret("68QtzUftP6UedWuuhgxsw4jV7TDsTjvyPnqUKvFA6G2LWKcvPjM",
                          VERSION_MAIN_SECRET, back));
    BB_CHECK(back == one);
    BB_CHECK(DecodeSecret("893ZaPboWd4EijnE6UCqAJhx4JAxTzVWc95vxuWwjaRc7gEQrNj",
                          VERSION_REGNET_SECRET, back));
    BB_CHECK(back == one);
}

BB_TEST(encoding_secret_decode_rejects_wrong_version_and_size) {
    ByteVec back(4, 0x09);
    BB_CHECK(!DecodeSecret("68QtzUftP6UedWuuhgxsw4jV7TDsTjvyPnqUKvFA6G2LWKcvPjM",
                           VERSION_REGNET_SECRET, back));
    BB_CHECK(back.empty());
    // An address is not a secret even under its own version byte.
    BB_CHECK(!DecodeSecret("B4T6pk2q5rdNmoYigB3PiZT5qJB6gZjQT4", VERSION_MAIN_ADDRESS, back));
    BB_CHECK(!DecodeSecret(Base58CheckEncode(VERSION_MAIN_SECRET, ByteVec(31, 0x05)),
                           VERSION_MAIN_SECRET, back));
    BB_CHECK(!DecodeSecret(Base58CheckEncode(VERSION_MAIN_SECRET, ByteVec(33, 0x05)),
                           VERSION_MAIN_SECRET, back));
    BB_CHECK(!DecodeSecret("", VERSION_MAIN_SECRET, back));
    BB_CHECK(!DecodeSecret("68QtzUftP6UedWuuhgxsw4jV7TDsTjvyPnqUKvFA6G2LWKcvPjN",
                           VERSION_MAIN_SECRET, back));
    BB_CHECK(DecodeSecret(Base58CheckEncode(VERSION_MAIN_SECRET, ByteVec(32, 0x05)),
                          VERSION_MAIN_SECRET, back));
    BB_CHECK(back == ByteVec(32, 0x05));
}
// consolidate addrman bucketing on shutdown
// guard signal handlers
// simplify Base58Check round trip
// inline ECDSA nonce handling
