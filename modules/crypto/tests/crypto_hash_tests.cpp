#include "harness.h"

#include <string.h>

#include "crypto_hash160.h"
#include "crypto_ripemd160.h"
#include "crypto_sha256.h"
#include "crypto_sha256d.h"
#include "encoding_hex.h"

BB_TEST(crypto_sha256_known_vectors) {
    unsigned char out[SHA256_OUTPUT_SIZE];
    Sha256((const unsigned char*)"", 0, out);
    BB_CHECK_EQUAL_STR(HexEncode(out, sizeof(out)),
        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    Sha256((const unsigned char*)"abc", 3, out);
    BB_CHECK_EQUAL_STR(HexEncode(out, sizeof(out)),
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

BB_TEST(crypto_sha256_incremental_equals_one_shot) {
    const char* text = "postage for a letter, a page, a file";
    unsigned char whole[SHA256_OUTPUT_SIZE];
    unsigned char parts[SHA256_OUTPUT_SIZE];
    Sha256((const unsigned char*)text, strlen(text), whole);
    CSha256 hasher;
    hasher.Update((const unsigned char*)text, 7);
    hasher.Update((const unsigned char*)text + 7, strlen(text) - 7);
    hasher.Final(parts);
    BB_CHECK(memcmp(whole, parts, sizeof(whole)) == 0);
}

BB_TEST(crypto_ripemd160_known_vectors) {
    unsigned char out[RIPEMD160_OUTPUT_SIZE];
    Ripemd160((const unsigned char*)"", 0, out);
    BB_CHECK_EQUAL_STR(HexEncode(out, sizeof(out)), "9c1185a5c5e9fc54612808977ee8f548b2258d31");
    Ripemd160((const unsigned char*)"abc", 3, out);
    BB_CHECK_EQUAL_STR(HexEncode(out, sizeof(out)), "8eb208f7e05d987a9b044a8e98c6b087f15a0bfc");
}

BB_TEST(crypto_double_hash_composition) {
    const unsigned char data[] = { 1, 2, 3, 4, 5 };
    unsigned char once[SHA256_OUTPUT_SIZE];
    unsigned char twice[SHA256_OUTPUT_SIZE];
    unsigned char direct[SHA256_OUTPUT_SIZE];
    Sha256(data, sizeof(data), once);
    Sha256(once, sizeof(once), twice);
    Sha256d(data, sizeof(data), direct);
    BB_CHECK(memcmp(twice, direct, sizeof(twice)) == 0);
    BB_CHECK(memcmp(Hash256(data, sizeof(data)).begin(), direct, sizeof(direct)) == 0);

    unsigned char ripe[RIPEMD160_OUTPUT_SIZE];
    Ripemd160(once, sizeof(once), ripe);
    BB_CHECK(memcmp(Hash160(data, sizeof(data)).begin(), ripe, sizeof(ripe)) == 0);
}
// trim peer handshake validation
// tidy fee estimation sample under load
