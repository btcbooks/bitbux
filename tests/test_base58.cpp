#include "harness.h"

#include <string.h>

#include <string>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "core_chain_params.h"
#include "encoding_hex.h"
#include "encoding_base58.h"
#include "encoding_base58check.h"
#include "encoding_address.h"
#include "crypto_hash160.h"
#include "crypto_key.h"
#include "crypto_pubkey.h"

// Textual key encodings of both networks. The expected strings were
// computed independently with the reference implementation of the formats
// (address versions 25 and 85, secret versions 153 and 213).

namespace {

const unsigned char MAIN_ADDRESS_VERSION = 25;
const unsigned char REGNET_ADDRESS_VERSION = 85;
const unsigned char MAIN_SECRET_VERSION = 153;
const unsigned char REGNET_SECRET_VERSION = 213;

const size_t ADDRESS_LENGTH = 34;
const size_t SECRET_TEXT_LENGTH = 51;
const unsigned int SWEEP_COUNT = 64;

struct CKeyVector {
    const char* m_secretHex;
    const char* m_keyIdHex;
    const char* m_addressMain;
    const char* m_addressRegnet;
    const char* m_secretMain;
    const char* m_secretRegnet;
};

const CKeyVector KEY_VECTORS[] = {
    {
        "0102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f20",
        "587c9bfc87a837a056f716c2f9de891adbc46c90",
        "BCWxMbzK6PmwpxcFrwynHDCim6iRc8gwLK",
        "bLo9S7sbhDaWtxyTL7xuNjXvXNB2DGK1Ho",
        "68RLjeouvuzQguwdS6F9y8MKhmy52FoyGWF9cQz3TuGaXNwT5pr",
        "8941KZjq4SZzn8owpsV7CNKnecvA2WNWUrVcFQFq7Dfr8mFkF1Q"
    },
    {
        "0000000000000000000000000000000000000000000000000000000000000001",
        "751e76e8199196d454941c45d1b3a323f1433bd6",
        "BF8MAsLp7aSfb9g9qGSHwzDerit8nAZAJX",
        "bPQYFPE6iQFEfA3MJSRR3WYrczLjWVjiWG",
        "68QtzUftP6UedWuuhgxsw4jV7TDsTjvyPnqUKvFA6G2LWKcvPjM",
        "893ZaPboWd4EijnE6UCqAJhx4JAxTzVWc95vxuWwjaRc7gEQrNj"
    },
    {
        "1111111111111111111111111111111111111111111111111111111111111111",
        "fc7250a211deddc70ee5a2738de5f07817351cef",
        "BTTtqoNb1jpGHG6f2qvrJSvim9XyirUegH",
        "bbk5vKFscZcqMGTrW1uyPyFvXQzaSWs3KW",
        "68YQwHy674FoEqYxRrwQs278uXXidzFhSqJp5PtckuMhLUPcgLS",
        "89B5XCu1EaqPL4RGpeBN6G5brNUoeEpEfBZGiPAQQDkxwsBLrNY"
    }
};

const size_t KEY_VECTOR_COUNT = sizeof(KEY_VECTORS) / sizeof(KEY_VECTORS[0]);

// Addresses of the smallest and the largest key identifier.
const char* const ZERO_ID_ADDRESS_MAIN = "B4T5ciTCkWauSqVAcVKy88ofjcSasUkSYU";
const char* const ZERO_ID_ADDRESS_REGNET = "bCjGhELVMLPUWqrN5fK6Df8sVsuBWTKAVN";
const char* const ONES_ID_ADDRESS_MAIN = "BTngbpkVTh3nGGdFdufHcG5TN7hXRi9hqj";
const char* const ONES_ID_ADDRESS_REGNET = "bc4sgLdn4WrMLGzT75eQhnQf8PA84zEPMf";

ByteVec FromHex(const char* hex) {
    ByteVec out;
    HexDecode(hex, out);
    return out;
}

// Key identifier from its digest bytes in hex (not the reversed number
// form that uint160::SetHex reads).
uint160 KeyIdFromDigestHex(const char* hex) {
    uint160 id;
    ByteVec bytes = FromHex(hex);
    if (bytes.size() == id.size()) {
        memcpy(id.begin(), &bytes[0], bytes.size());
    }
    return id;
}

uint160 SweepId(unsigned int n) {
    unsigned char seed[2];
    seed[0] = (unsigned char)(n & 0xff);
    seed[1] = (unsigned char)((n >> 8) & 0xff);
    return Hash160(seed, sizeof(seed));
}

} // namespace

BB_TEST(top_base58_network_versions_match_params) {
    BB_CHECK(ParamsFor(NETWORK_MAIN).m_addressVersion == MAIN_ADDRESS_VERSION);
    BB_CHECK(ParamsFor(NETWORK_REGNET).m_addressVersion == REGNET_ADDRESS_VERSION);
    BB_CHECK(ParamsFor(NETWORK_MAIN).m_secretVersion == MAIN_SECRET_VERSION);
    BB_CHECK(ParamsFor(NETWORK_REGNET).m_secretVersion == REGNET_SECRET_VERSION);
}

BB_TEST(top_base58_raw_vectors) {
    BB_CHECK_EQUAL_STR(Base58Encode(ByteVec()), "");
    BB_CHECK_EQUAL_STR(Base58Encode(FromHex("00")), "1");
    BB_CHECK_EQUAL_STR(Base58Encode(FromHex("000001")), "112");
    BB_CHECK_EQUAL_STR(Base58Encode(FromHex("39")), "z");
    BB_CHECK_EQUAL_STR(Base58Encode(FromHex("3a")), "21");
    BB_CHECK_EQUAL_STR(Base58Encode(FromHex("ffffffffffffffff")), "jpXCZedGfVQ");

    const char* text = "hello world";
    BB_CHECK_EQUAL_STR(Base58Encode((const unsigned char*)text, strlen(text)),
                       "StV1DL6CwTryKyV");

    ByteVec back;
    BB_CHECK(Base58Decode("StV1DL6CwTryKyV", back));
    BB_CHECK_EQUAL_STR(std::string(back.begin(), back.end()), text);
    BB_CHECK(Base58Decode("112", back));
    BB_CHECK_EQUAL_STR(HexEncode(back), "000001");
    BB_CHECK(Base58Decode("", back));
    BB_CHECK(back.empty());
}

BB_TEST(top_base58_alphabet_and_bad_digits) {
    BB_CHECK(strlen(BASE58_ALPHABET) == 58);
    for (int i = 0; i < 58; ++i) {
        BB_CHECK(Base58DigitValue(BASE58_ALPHABET[i]) == i);
    }
    // The four look-alike characters are left out of the alphabet.
    const char excluded[] = { '0', 'O', 'I', 'l', ' ', '+', '/', '_' };
    for (size_t i = 0; i < sizeof(excluded); ++i) {
        BB_CHECK(Base58DigitValue(excluded[i]) == -1);
        std::string text = "abc";
        text += excluded[i];
        ByteVec out;
        BB_CHECK(!Base58Decode(text, out));
    }
    BB_CHECK(Base58DigitValue((char)0x80) == -1);
    BB_CHECK(Base58DigitValue((char)0xff) == -1);
}

BB_TEST(top_base58_address_vectors_both_networks) {
    for (size_t i = 0; i < KEY_VECTOR_COUNT; ++i) {
        const CKeyVector& v = KEY_VECTORS[i];
        uint160 keyId = KeyIdFromDigestHex(v.m_keyIdHex);

        BB_CHECK_EQUAL_STR(EncodeAddress(keyId, MAIN_ADDRESS_VERSION), v.m_addressMain);
        BB_CHECK_EQUAL_STR(EncodeAddress(keyId, REGNET_ADDRESS_VERSION), v.m_addressRegnet);

        uint160 back;
        BB_CHECK(DecodeAddress(v.m_addressMain, MAIN_ADDRESS_VERSION, back));
        BB_CHECK(back == keyId);
        uint160 backReg;
        BB_CHECK(DecodeAddress(v.m_addressRegnet, REGNET_ADDRESS_VERSION, backReg));
        BB_CHECK(backReg == keyId);

        // Wrong network.
        uint160 crossed;
        BB_CHECK(!DecodeAddress(v.m_addressMain, REGNET_ADDRESS_VERSION, crossed));
        BB_CHECK(!DecodeAddress(v.m_addressRegnet, MAIN_ADDRESS_VERSION, crossed));

        // The low-level form agrees with the address helpers.
        unsigned char version = 0;
        ByteVec payload;
        BB_CHECK(Base58CheckDecode(v.m_addressMain, &version, payload));
        BB_CHECK(version == MAIN_ADDRESS_VERSION);
        BB_CHECK_EQUAL_STR(HexEncode(payload), v.m_keyIdHex);
    }
}

BB_TEST(top_base58_secret_vectors_both_networks) {
    for (size_t i = 0; i < KEY_VECTOR_COUNT; ++i) {
        const CKeyVector& v = KEY_VECTORS[i];
        ByteVec secret = FromHex(v.m_secretHex);
        BB_CHECK(secret.size() == SECRET_SIZE);

        BB_CHECK_EQUAL_STR(EncodeSecret(secret, MAIN_SECRET_VERSION), v.m_secretMain);
        BB_CHECK_EQUAL_STR(EncodeSecret(secret, REGNET_SECRET_VERSION), v.m_secretRegnet);
        BB_CHECK(strlen(v.m_secretMain) == SECRET_TEXT_LENGTH);

        ByteVec back;
        BB_CHECK(DecodeSecret(v.m_secretMain, MAIN_SECRET_VERSION, back));
        BB_CHECK(back == secret);
        ByteVec backReg;
        BB_CHECK(DecodeSecret(v.m_secretRegnet, REGNET_SECRET_VERSION, backReg));
        BB_CHECK(backReg == secret);

        ByteVec crossed;
        BB_CHECK(!DecodeSecret(v.m_secretMain, REGNET_SECRET_VERSION, crossed));
        BB_CHECK(!DecodeSecret(v.m_secretRegnet, MAIN_SECRET_VERSION, crossed));

        // A secret is not an address and the other way round.
        uint160 notAnId;
        BB_CHECK(!DecodeAddress(v.m_secretMain, MAIN_ADDRESS_VERSION, notAnId));
        BB_CHECK(!DecodeSecret(v.m_addressMain, MAIN_SECRET_VERSION, crossed));

        // The decoded secret leads to the address of the same vector.
        CKey key;
        BB_CHECK(key.SetSecret(back));
        BB_CHECK_EQUAL_STR(EncodeAddress(key.GetPubKey().GetId(), MAIN_ADDRESS_VERSION),
                           v.m_addressMain);
        BB_CHECK_EQUAL_STR(EncodeAddress(key.GetPubKey().GetId(), REGNET_ADDRESS_VERSION),
                           v.m_addressRegnet);
    }
}

BB_TEST(top_base58_extreme_key_ids) {
    uint160 zero;
    zero.SetNull();
    uint160 ones;
    memset(ones.begin(), 0xff, ones.size());

    BB_CHECK_EQUAL_STR(EncodeAddress(zero, MAIN_ADDRESS_VERSION), ZERO_ID_ADDRESS_MAIN);
    BB_CHECK_EQUAL_STR(EncodeAddress(zero, REGNET_ADDRESS_VERSION), ZERO_ID_ADDRESS_REGNET);
    BB_CHECK_EQUAL_STR(EncodeAddress(ones, MAIN_ADDRESS_VERSION), ONES_ID_ADDRESS_MAIN);
    BB_CHECK_EQUAL_STR(EncodeAddress(ones, REGNET_ADDRESS_VERSION), ONES_ID_ADDRESS_REGNET);

    uint160 back;
    BB_CHECK(DecodeAddress(ZERO_ID_ADDRESS_MAIN, MAIN_ADDRESS_VERSION, back));
    BB_CHECK(back.IsNull());
    BB_CHECK(DecodeAddress(ONES_ID_ADDRESS_REGNET, REGNET_ADDRESS_VERSION, back));
    BB_CHECK(back == ones);
}

BB_TEST(top_base58_address_shape_sweep) {
    // The smallest and the largest identifier both give 34 characters with
    // the same first one, so every identifier in between does as well.
    for (unsigned int n = 0; n < SWEEP_COUNT; ++n) {
        uint160 keyId = SweepId(n);
        std::string mainText = EncodeAddress(keyId, MAIN_ADDRESS_VERSION);
        std::string regText = EncodeAddress(keyId, REGNET_ADDRESS_VERSION);
        BB_CHECK(mainText.size() == ADDRESS_LENGTH);
        BB_CHECK(regText.size() == ADDRESS_LENGTH);
        BB_CHECK(!mainText.empty() && mainText[0] == 'B');
        BB_CHECK(!regText.empty() && regText[0] == 'b');

        uint160 back;
        BB_CHECK(DecodeAddress(mainText, MAIN_ADDRESS_VERSION, back));
        BB_CHECK(back == keyId);
        BB_CHECK(DecodeAddress(regText, REGNET_ADDRESS_VERSION, back));
        BB_CHECK(back == keyId);
    }
}

BB_TEST(top_base58_checksum_detects_changes) {
    const std::string address = KEY_VECTORS[0].m_addressMain;

    // Replacing any single character with another digit of the alphabet
    // must break the checksum (or the version).
    size_t accepted = 0;
    for (size_t pos = 0; pos < address.size(); ++pos) {
        std::string changed = address;
        changed[pos] = (address[pos] == '2') ? '3' : '2';
        uint160 id;
        if (DecodeAddress(changed, MAIN_ADDRESS_VERSION, id)) {
            ++accepted;
        }
    }
    BB_CHECK(accepted == 0);

    uint160 id;
    BB_CHECK(!DecodeAddress("", MAIN_ADDRESS_VERSION, id));
    BB_CHECK(!DecodeAddress(address.substr(0, address.size() - 1), MAIN_ADDRESS_VERSION, id));
    BB_CHECK(!DecodeAddress(address + "1", MAIN_ADDRESS_VERSION, id));
    BB_CHECK(!DecodeAddress(address + " ", MAIN_ADDRESS_VERSION, id));
    BB_CHECK(!DecodeAddress("0" + address.substr(1), MAIN_ADDRESS_VERSION, id));

    // Too short to hold a version and a checksum.
    unsigned char version = 0;
    ByteVec payload;
    BB_CHECK(!Base58CheckDecode("", &version, payload));
    BB_CHECK(!Base58CheckDecode("1111", &version, payload));
    BB_CHECK(!Base58CheckDecode("2g", &version, payload));
}

BB_TEST(top_base58_check_payload_lengths) {
    // Payloads that are not 20 bytes carry a valid checksum but are not
    // addresses; payloads that are not 32 bytes are not secrets.
    ByteVec shortId(uint160::WIDTH - 1, 0x42);
    ByteVec longId(uint160::WIDTH + 1, 0x42);
    std::string shortText = Base58CheckEncode(MAIN_ADDRESS_VERSION, shortId);
    std::string longText = Base58CheckEncode(MAIN_ADDRESS_VERSION, longId);

    unsigned char version = 0;
    ByteVec payload;
    BB_CHECK(Base58CheckDecode(shortText, &version, payload));
    BB_CHECK(version == MAIN_ADDRESS_VERSION);
    BB_CHECK(payload == shortId);
    BB_CHECK(Base58CheckDecode(longText, &version, payload));
    BB_CHECK(payload == longId);

    uint160 id;
    BB_CHECK(!DecodeAddress(shortText, MAIN_ADDRESS_VERSION, id));
    BB_CHECK(!DecodeAddress(longText, MAIN_ADDRESS_VERSION, id));

    ByteVec shortSecret(SECRET_SIZE - 1, 0x42);
    ByteVec secret;
    BB_CHECK(!DecodeSecret(Base58CheckEncode(MAIN_SECRET_VERSION, shortSecret),
                           MAIN_SECRET_VERSION, secret));

    // An empty payload is still a well formed checked string.
    std::string emptyText = Base58CheckEncode(MAIN_ADDRESS_VERSION, ByteVec());
    BB_CHECK(Base58CheckDecode(emptyText, &version, payload));
    BB_CHECK(version == MAIN_ADDRESS_VERSION);
    BB_CHECK(payload.empty());

    // Version zero shows as a leading first digit of the alphabet.
    ByteVec twenty(uint160::WIDTH, 0x42);
    std::string zeroVersion = Base58CheckEncode(0, twenty);
    BB_CHECK(!zeroVersion.empty() && zeroVersion[0] == '1');
    BB_CHECK(Base58CheckDecode(zeroVersion, &version, payload));
    BB_CHECK(version == 0);
    BB_CHECK(payload == twenty);
}
// split checkqueue batching
