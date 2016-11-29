#include "harness.h"

#include <string.h>

#include "crypto_ecdsa_signature.h"
#include "crypto_hmac_sha512.h"
#include "crypto_random.h"
#include "encoding_hex.h"

BB_TEST(crypto_signature_der_round_trip) {
    unsigned char r[ECDSA_SCALAR_SIZE];
    unsigned char s[ECDSA_SCALAR_SIZE];
    memset(r, 0, sizeof(r));
    memset(s, 0, sizeof(s));
    r[0] = 0x80;
    r[31] = 0x01;
    s[31] = 0x7f;
    CEcdsaSignature sig;
    sig.Set(r, s);
    ByteVec der;
    sig.EncodeDer(der);
    // A leading 0x80 byte needs a zero in front; a small value is one byte.
    BB_CHECK(der.size() == 2 + 2 + 33 + 2 + 1);
    CEcdsaSignature parsed;
    BB_CHECK(parsed.ParseDer(der));
    BB_CHECK(memcmp(parsed.R(), r, sizeof(r)) == 0);
    BB_CHECK(memcmp(parsed.S(), s, sizeof(s)) == 0);
}

BB_TEST(crypto_signature_der_strictness) {
    CEcdsaSignature sig;
    ByteVec der;
    BB_CHECK(HexDecode("3006020101020101", der));
    BB_CHECK(sig.ParseDer(der));
    // Trailing byte.
    BB_CHECK(HexDecode("300602010102010100", der));
    BB_CHECK(!sig.ParseDer(der));
    // Superfluous leading zero.
    BB_CHECK(HexDecode("300702020001020101", der));
    BB_CHECK(!sig.ParseDer(der));
    // Negative integer.
    BB_CHECK(HexDecode("3006020181020101", der));
    BB_CHECK(!sig.ParseDer(der));
    // Wrong outer tag and empty input.
    BB_CHECK(HexDecode("3106020101020101", der));
    BB_CHECK(!sig.ParseDer(der));
    BB_CHECK(!sig.ParseDer(ByteVec()));
}

BB_TEST(crypto_signature_low_s_normalization) {
    unsigned char r[ECDSA_SCALAR_SIZE];
    unsigned char s[ECDSA_SCALAR_SIZE];
    memset(r, 0, sizeof(r));
    r[31] = 1;
    memset(s, 0xff, sizeof(s));
    s[0] = 0x80;
    CEcdsaSignature sig;
    sig.Set(r, s);
    BB_CHECK(!sig.IsLowS());
    BB_CHECK(sig.Normalize());
    BB_CHECK(sig.IsLowS());
    BB_CHECK(!sig.Normalize());
}

BB_TEST(crypto_hmac_sha512_rfc4231_case_2) {
    unsigned char out[HMAC_SHA512_OUTPUT_SIZE];
    const char* key = "Jefe";
    const char* data = "what do ya want for nothing?";
    HmacSha512((const unsigned char*)key, strlen(key),
               (const unsigned char*)data, strlen(data), out);
    BB_CHECK_EQUAL_STR(HexEncode(out, sizeof(out)),
        "164b7a7bfcf819e2e395fbe73b56e0a387bd64222e831fd610270cd7ea250554"
        "9758bf75c05a994a6d034f65f8f0e6fdcaeab1a34d4a6b4b636e070a38bce737");
}

BB_TEST(crypto_random_range_bounds) {
    BB_CHECK(RandomRange(0) == 0);
    BB_CHECK(RandomRange(1) == 0);
    for (int i = 0; i < 100; ++i) {
        BB_CHECK(RandomRange(10) < 10);
    }
    BB_CHECK(RandomUint256() != RandomUint256());
}
// simplify orphan block handling
// tighten script interpreter stack
// trim txmempool trim in the p2p layer
// consolidate ban score accounting during reindex
// harden OpenSSL RAND seeding on shutdown
// fix ECDSA nonce handling on shutdown
