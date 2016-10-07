#include "keystore_kdf.h"

#include <string.h>

#include <openssl/crypto.h>
#include <openssl/evp.h>

#include "crypto_hmac_sha512.h"
#include "util_log.h"

namespace {

// Padding is on for every cipher context of the purse.
const int AES_PADDING_ENABLED = 1;

// Return value of the EVP calls on success.
const int EVP_SUCCESS = 1;

bool CipherSizesValid(const ByteVec& key32, const ByteVec& iv16) {
    return key32.size() == KDF_KEY_SIZE && iv16.size() == KDF_IV_SIZE;
}

}

void WipeBytes(ByteVec& bytes) {
    if (!bytes.empty()) {
        OPENSSL_cleanse(&bytes[0], bytes.size());
    }
    bytes.clear();
}

bool DeriveKey(const std::string& passphrase, const ByteVec& salt, uint32 iterations,
               ByteVec& key32, ByteVec& iv16) {
    WipeBytes(key32);
    WipeBytes(iv16);
    if (iterations == 0) {
        return LogError("DeriveKey: the iteration count must be at least one");
    }

    ByteVec seed(passphrase.begin(), passphrase.end());
    seed.insert(seed.end(), salt.begin(), salt.end());

    unsigned char block[KDF_DIGEST_SIZE];
    unsigned char next[KDF_DIGEST_SIZE];
    if (seed.empty()) {
        // The digest of the empty string; the pointer is not read.
        Sha512(block, 0, block);
    } else {
        Sha512(&seed[0], seed.size(), block);
    }
    for (uint32 i = 1; i < iterations; i++) {
        Sha512(block, KDF_DIGEST_SIZE, next);
        memcpy(block, next, KDF_DIGEST_SIZE);
    }

    key32.assign(block, block + KDF_KEY_SIZE);
    iv16.assign(block + KDF_KEY_SIZE, block + KDF_KEY_SIZE + KDF_IV_SIZE);

    WipeBytes(seed);
    OPENSSL_cleanse(block, sizeof(block));
    OPENSSL_cleanse(next, sizeof(next));
    return true;
}

bool AesEncrypt(const ByteVec& key32, const ByteVec& iv16, const ByteVec& plain,
                ByteVec& cipher) {
    cipher.clear();
    if (!CipherSizesValid(key32, iv16)) {
        return LogError("AesEncrypt: key of %u bytes or vector of %u bytes is not usable",
                        (unsigned int)key32.size(), (unsigned int)iv16.size());
    }
    if (plain.size() > AES_MAX_INPUT_SIZE) {
        return LogError("AesEncrypt: plaintext of %llu bytes is too long",
                        (unsigned long long)plain.size());
    }

    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (ctx == NULL) {
        return LogError("AesEncrypt: no cipher context available");
    }

    // The padding adds between one byte and a whole block.
    ByteVec out(plain.size() + AES_BLOCK_BYTES);
    int written = 0;
    int finalLen = 0;
    bool ok = EVP_EncryptInit_ex(ctx, EVP_aes_256_cbc(), NULL, &key32[0], &iv16[0]) == EVP_SUCCESS;
    if (ok) {
        ok = EVP_CIPHER_CTX_set_padding(ctx, AES_PADDING_ENABLED) == EVP_SUCCESS;
    }
    if (ok && !plain.empty()) {
        ok = EVP_EncryptUpdate(ctx, &out[0], &written, &plain[0], (int)plain.size()) == EVP_SUCCESS;
    }
    if (ok) {
        ok = EVP_EncryptFinal_ex(ctx, &out[0] + written, &finalLen) == EVP_SUCCESS;
    }
    EVP_CIPHER_CTX_free(ctx);

    if (!ok || written < 0 || finalLen < 0 ||
        (size_t)written + (size_t)finalLen > out.size()) {
        WipeBytes(out);
        return LogError("AesEncrypt: the cipher refused the input");
    }
    out.resize((size_t)written + (size_t)finalLen);
    cipher.swap(out);
    return true;
}

bool AesDecrypt(const ByteVec& key32, const ByteVec& iv16, const ByteVec& cipher,
                ByteVec& plain) {
    WipeBytes(plain);
    if (!CipherSizesValid(key32, iv16)) {
        return LogError("AesDecrypt: key of %u bytes or vector of %u bytes is not usable",
                        (unsigned int)key32.size(), (unsigned int)iv16.size());
    }
    if (cipher.empty() || cipher.size() % AES_BLOCK_BYTES != 0 ||
        cipher.size() > AES_MAX_INPUT_SIZE + AES_BLOCK_BYTES) {
        return LogError("AesDecrypt: ciphertext of %llu bytes is not a whole number of blocks",
                        (unsigned long long)cipher.size());
    }

    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (ctx == NULL) {
        return LogError("AesDecrypt: no cipher context available");
    }

    ByteVec out(cipher.size() + AES_BLOCK_BYTES);
    int written = 0;
    int finalLen = 0;
    bool ok = EVP_DecryptInit_ex(ctx, EVP_aes_256_cbc(), NULL, &key32[0], &iv16[0]) == EVP_SUCCESS;
    if (ok) {
        ok = EVP_CIPHER_CTX_set_padding(ctx, AES_PADDING_ENABLED) == EVP_SUCCESS;
    }
    if (ok) {
        ok = EVP_DecryptUpdate(ctx, &out[0], &written, &cipher[0], (int)cipher.size()) == EVP_SUCCESS;
    }
    if (ok) {
        // Fails here when the padding is not well formed.
        ok = EVP_DecryptFinal_ex(ctx, &out[0] + written, &finalLen) == EVP_SUCCESS;
    }
    EVP_CIPHER_CTX_free(ctx);

    if (!ok || written < 0 || finalLen < 0 ||
        (size_t)written + (size_t)finalLen > out.size()) {
        WipeBytes(out);
        // A wrong passphrase ends up here; that is an expected event, so
        // it is recorded only as chatter.
        LogDebug("keystore", "AesDecrypt: padding check failed");
        return false;
    }
    size_t total = (size_t)written + (size_t)finalLen;
    if (total > 0) {
        plain.assign(out.begin(), out.begin() + (long)total);
    }
    WipeBytes(out);
    return true;
}
// document script cache
// fix logging categories
// tidy miner policy check in the p2p layer
// guard addr relay in the RPC path
// tidy tx relay filter in the RPC path
