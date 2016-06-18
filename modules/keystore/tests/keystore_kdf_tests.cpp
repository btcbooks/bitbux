#include "harness.h"

#include <string>

#include "core_types.h"
#include "encoding_hex.h"
#include "keystore_kdf.h"

namespace {

ByteVec TestSalt() {
    ByteVec salt;
    for (unsigned char i = 0; i < 8; i++) {
        salt.push_back(i);
    }
    return salt;
}

ByteVec Filled(size_t len, unsigned char first) {
    ByteVec out;
    for (size_t i = 0; i < len; i++) {
        out.push_back((unsigned char)(first + i));
    }
    return out;
}

}

BB_TEST(keystore_kdf_known_vectors) {
    // SHA-512 iterated over "bitbux purse" || 00 01 .. 07, computed with
    // an independent implementation.
    ByteVec key;
    ByteVec iv;
    BB_CHECK(DeriveKey("bitbux purse", TestSalt(), 1, key, iv));
    BB_CHECK_EQUAL_STR(HexEncode(key),
                       "6c3bc12278c5bf34c1b447f49e7bf0e8811f95ff6bacc6ed59f2f7d618967989");
    BB_CHECK_EQUAL_STR(HexEncode(iv), "2a4beb3fe33bcaa0f0b437d1658e827d");

    BB_CHECK(DeriveKey("bitbux purse", TestSalt(), 3, key, iv));
    BB_CHECK_EQUAL_STR(HexEncode(key),
                       "7c4a382cac452a6e7fd77c226624caf2023b3cc7549767cc7bdd8cd1af03991c");
    BB_CHECK_EQUAL_STR(HexEncode(iv), "61f6d5c75ab7e1471bbaf3b4756a526b");
}

BB_TEST(keystore_kdf_deterministic_and_sized) {
    ByteVec key1;
    ByteVec iv1;
    ByteVec key2;
    ByteVec iv2;
    BB_CHECK(DeriveKey("passphrase", TestSalt(), 100, key1, iv1));
    BB_CHECK(DeriveKey("passphrase", TestSalt(), 100, key2, iv2));
    BB_CHECK(key1.size() == KDF_KEY_SIZE);
    BB_CHECK(iv1.size() == KDF_IV_SIZE);
    BB_CHECK(key1 == key2);
    BB_CHECK(iv1 == iv2);
}

BB_TEST(keystore_kdf_sensitive_to_every_input) {
    ByteVec key;
    ByteVec iv;
    ByteVec otherKey;
    ByteVec otherIv;
    BB_CHECK(DeriveKey("passphrase", TestSalt(), 100, key, iv));

    BB_CHECK(DeriveKey("passphrasf", TestSalt(), 100, otherKey, otherIv));
    BB_CHECK(otherKey != key);
    BB_CHECK(otherIv != iv);

    ByteVec salt = TestSalt();
    salt[7] ^= 0x01;
    BB_CHECK(DeriveKey("passphrase", salt, 100, otherKey, otherIv));
    BB_CHECK(otherKey != key);
    BB_CHECK(otherIv != iv);

    BB_CHECK(DeriveKey("passphrase", TestSalt(), 99, otherKey, otherIv));
    BB_CHECK(otherKey != key);
    BB_CHECK(DeriveKey("passphrase", TestSalt(), 101, otherKey, otherIv));
    BB_CHECK(otherKey != key);
}

BB_TEST(keystore_kdf_boundaries) {
    ByteVec key = Filled(KDF_KEY_SIZE, 1);
    ByteVec iv = Filled(KDF_IV_SIZE, 1);
    // Zero iterations is refused and leaves no stale output behind.
    BB_CHECK(!DeriveKey("passphrase", TestSalt(), 0, key, iv));
    BB_CHECK(key.empty());
    BB_CHECK(iv.empty());

    // Empty passphrase and empty salt still hash: the digest of nothing.
    ByteVec emptyKey;
    ByteVec emptyIv;
    BB_CHECK(DeriveKey("", ByteVec(), 1, emptyKey, emptyIv));
    BB_CHECK_EQUAL_STR(HexEncode(emptyKey),
                       "cf83e1357eefb8bdf1542850d66d8007d620e4050b5715dc83f4a921d36ce9ce");
    BB_CHECK_EQUAL_STR(HexEncode(emptyIv), "47d0d13c5d85f2b0ff8318d2877eec2f");

    // Passphrase and salt are simply concatenated.
    ByteVec joinedKey;
    ByteVec joinedIv;
    ByteVec salt;
    salt.push_back('c');
    BB_CHECK(DeriveKey("ab", salt, 1, key, iv));
    BB_CHECK(DeriveKey("abc", ByteVec(), 1, joinedKey, joinedIv));
    BB_CHECK(key == joinedKey);
    BB_CHECK(iv == joinedIv);
}

BB_TEST(keystore_aes_round_trip_lengths) {
    ByteVec key = Filled(KDF_KEY_SIZE, 0x10);
    ByteVec iv = Filled(KDF_IV_SIZE, 0x80);
    const size_t lengths[] = { 0, 1, 15, 16, 17, 31, 32, 33, 48, 100 };
    for (size_t i = 0; i < sizeof(lengths) / sizeof(lengths[0]); i++) {
        ByteVec plain = Filled(lengths[i], 0x40);
        ByteVec cipher;
        ByteVec back = Filled(5, 0);
        BB_CHECK(AesEncrypt(key, iv, plain, cipher));
        // Padding always adds between one byte and a whole block.
        BB_CHECK(cipher.size() == (lengths[i] / AES_BLOCK_BYTES + 1) * AES_BLOCK_BYTES);
        BB_CHECK(AesDecrypt(key, iv, cipher, back));
        BB_CHECK(back == plain);
    }
}

BB_TEST(keystore_aes_deterministic_and_keyed) {
    ByteVec key = Filled(KDF_KEY_SIZE, 0x10);
    ByteVec iv = Filled(KDF_IV_SIZE, 0x80);
    ByteVec plain = Filled(32, 0x40);
    ByteVec cipher1;
    ByteVec cipher2;
    BB_CHECK(AesEncrypt(key, iv, plain, cipher1));
    BB_CHECK(AesEncrypt(key, iv, plain, cipher2));
    BB_CHECK(cipher1 == cipher2);
    BB_CHECK(ByteVec(cipher1.begin(), cipher1.begin() + 32) != plain);

    ByteVec otherKey = key;
    otherKey[0] ^= 0x01;
    BB_CHECK(AesEncrypt(otherKey, iv, plain, cipher2));
    BB_CHECK(cipher1 != cipher2);

    ByteVec otherIv = iv;
    otherIv[15] ^= 0x01;
    BB_CHECK(AesEncrypt(key, otherIv, plain, cipher2));
    BB_CHECK(cipher1 != cipher2);
}

BB_TEST(keystore_aes_wrong_key_never_returns_plaintext) {
    ByteVec key = Filled(KDF_KEY_SIZE, 0x10);
    ByteVec iv = Filled(KDF_IV_SIZE, 0x80);
    ByteVec plain = Filled(32, 0x40);
    ByteVec cipher;
    BB_CHECK(AesEncrypt(key, iv, plain, cipher));

    // A wrong key normally trips the padding check; in the rare case the
    // padding happens to look valid the bytes still differ.
    for (unsigned char bit = 0; bit < 8; bit++) {
        ByteVec wrong = key;
        wrong[31] ^= (unsigned char)(1 << bit);
        ByteVec back;
        bool ok = AesDecrypt(wrong, iv, cipher, back);
        BB_CHECK(!ok || back != plain);
        if (!ok) {
            BB_CHECK(back.empty());
        }
    }
}

BB_TEST(keystore_aes_wrong_iv_damages_first_block_only) {
    ByteVec key = Filled(KDF_KEY_SIZE, 0x10);
    ByteVec iv = Filled(KDF_IV_SIZE, 0x80);
    ByteVec plain = Filled(40, 0x40);
    ByteVec cipher;
    BB_CHECK(AesEncrypt(key, iv, plain, cipher));

    // In CBC mode the vector enters only the first block, so the padding
    // in the last block stays valid and one flipped bit comes back as one
    // flipped bit.
    ByteVec wrongIv = iv;
    wrongIv[3] ^= 0x20;
    ByteVec back;
    BB_CHECK(AesDecrypt(key, wrongIv, cipher, back));
    BB_CHECK(back.size() == plain.size());
    BB_CHECK(back != plain);
    ByteVec expected = plain;
    expected[3] ^= 0x20;
    BB_CHECK(back == expected);
}

BB_TEST(keystore_aes_rejects_bad_sizes) {
    ByteVec key = Filled(KDF_KEY_SIZE, 0x10);
    ByteVec iv = Filled(KDF_IV_SIZE, 0x80);
    ByteVec plain = Filled(20, 0x40);
    ByteVec cipher;
    ByteVec back;

    BB_CHECK(!AesEncrypt(Filled(KDF_KEY_SIZE - 1, 1), iv, plain, cipher));
    BB_CHECK(cipher.empty());
    BB_CHECK(!AesEncrypt(Filled(KDF_KEY_SIZE + 1, 1), iv, plain, cipher));
    BB_CHECK(!AesEncrypt(key, Filled(KDF_IV_SIZE - 1, 1), plain, cipher));
    BB_CHECK(!AesEncrypt(ByteVec(), ByteVec(), plain, cipher));

    BB_CHECK(AesEncrypt(key, iv, plain, cipher));
    BB_CHECK(!AesDecrypt(Filled(KDF_KEY_SIZE - 1, 1), iv, cipher, back));
    BB_CHECK(!AesDecrypt(key, Filled(KDF_IV_SIZE + 1, 1), cipher, back));

    // Ciphertext must be a non-empty whole number of blocks.
    BB_CHECK(!AesDecrypt(key, iv, ByteVec(), back));
    ByteVec shortCipher(cipher.begin(), cipher.end() - 1);
    BB_CHECK(!AesDecrypt(key, iv, shortCipher, back));
    ByteVec longCipher = cipher;
    longCipher.push_back(0);
    BB_CHECK(!AesDecrypt(key, iv, longCipher, back));
    BB_CHECK(back.empty());
}

BB_TEST(keystore_kdf_wipe_bytes) {
    ByteVec bytes = Filled(10, 1);
    WipeBytes(bytes);
    BB_CHECK(bytes.empty());
    WipeBytes(bytes);
    BB_CHECK(bytes.empty());
}
// clean up shutdown sequence in the p2p layer
