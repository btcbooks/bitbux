#include "harness.h"

#include <string.h>

#include <string>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "core_chain_params.h"
#include "encoding_hex.h"
#include "encoding_address.h"
#include "crypto_sha256.h"
#include "crypto_sha256d.h"
#include "crypto_ripemd160.h"
#include "crypto_hash160.h"
#include "crypto_hmac_sha512.h"
#include "crypto_random.h"
#include "crypto_pubkey.h"
#include "crypto_key.h"
#include "crypto_ecdsa_signature.h"
#include "crypto_ecdsa.h"

// Cross-module checks of the hashing and signing layer: published digests,
// the chain secret -> public key -> key identifier -> address -> key
// identifier, and the handling of the two S values of a signature.

namespace {

// Order of the secp256k1 group, most significant byte first.
const char* const GROUP_ORDER_HEX =
    "fffffffffffffffffffffffffffffffebaaedce6af48a03bbfd25e8cd0364141";
const char* const GROUP_ORDER_MINUS_ONE_HEX =
    "fffffffffffffffffffffffffffffffebaaedce6af48a03bbfd25e8cd0364140";

// Secret 01 02 .. 20 and what the reference computation derives from it.
const char* const SECRET_A_PUBKEY_HEX =
    "0284bf7562262bbd6940085748f3be6afa52ae317155181ece31b66351ccffa4b0";
const char* const SECRET_A_KEY_ID_HEX = "587c9bfc87a837a056f716c2f9de891adbc46c90";
const char* const SECRET_A_ADDRESS_MAIN = "BCWxMbzK6PmwpxcFrwynHDCim6iRc8gwLK";
const char* const SECRET_A_ADDRESS_REGNET = "bLo9S7sbhDaWtxyTL7xuNjXvXNB2DGK1Ho";

// Secret one: its public key is the generator of the group.
const char* const GENERATOR_PUBKEY_HEX =
    "0279be667ef9dcbbac55a06295ce870b07029bfcdb2dce28d959f2815b16f81798";
const char* const GENERATOR_KEY_ID_HEX = "751e76e8199196d454941c45d1b3a323f1433bd6";

// Signature by secret A over the double SHA-256 of SIGNED_TEXT, produced
// by the reference computation with a fixed per-signature secret.
const char* const SIGNED_TEXT = "bitbux signature vector";
const char* const SIGNED_TEXT_HASH_HEX =
    "a03c6f7cfd00fc00fdbc26211ef3baa1740c97e54832acaccf9ad5c5a43fee0d";
const char* const REFERENCE_SIGNATURE_HEX =
    "3045022100bb50e2d89a4ed70663d080659fe0ad4b9bc3e06c17a227433966cb59ceee020d"
    "022012dcbac0f9087aab22809ec7623745ccdda02343671452b902dfdb3d172cd487";

const size_t SIGN_ROUNDS = 16;
const unsigned char COMPACT_HEADER_MIN = 31;
const unsigned char COMPACT_HEADER_MAX = 34;

ByteVec FromHex(const char* hex) {
    ByteVec out;
    HexDecode(hex, out);
    return out;
}

ByteVec SecretA() {
    ByteVec secret;
    for (unsigned int i = 1; i <= SECRET_SIZE; ++i) {
        secret.push_back((unsigned char)i);
    }
    return secret;
}

ByteVec SecretOne() {
    ByteVec secret(SECRET_SIZE, 0);
    secret[SECRET_SIZE - 1] = 1;
    return secret;
}

std::string DigestHex(const uint256& h) {
    return HexEncode(h.begin(), h.size());
}

std::string DigestHex(const uint160& h) {
    return HexEncode(h.begin(), h.size());
}

// Hash of a text with a counter appended; gives distinct messages to sign.
uint256 MessageHash(unsigned int n) {
    std::string text = "message ";
    text += (char)('a' + n % 26);
    text += (char)('a' + (n / 26) % 26);
    return Hash256((const unsigned char*)text.data(), text.size());
}

// out = order - s, both 32-byte big-endian numbers. s must be below the
// order.
void OrderMinus(const unsigned char* s, unsigned char* out) {
    ByteVec order = FromHex(GROUP_ORDER_HEX);
    int borrow = 0;
    for (int i = (int)ECDSA_SCALAR_SIZE - 1; i >= 0; --i) {
        int diff = (int)order[(size_t)i] - (int)s[i] - borrow;
        if (diff < 0) {
            diff += 256;
            borrow = 1;
        } else {
            borrow = 0;
        }
        out[i] = (unsigned char)diff;
    }
}

} // namespace

BB_TEST(top_crypto_sha256_published_digests) {
    unsigned char out[SHA256_OUTPUT_SIZE];
    Sha256((const unsigned char*)"abc", 3, out);
    BB_CHECK_EQUAL_STR(HexEncode(out, sizeof(out)),
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");

    Sha256((const unsigned char*)"", 0, out);
    BB_CHECK_EQUAL_STR(HexEncode(out, sizeof(out)),
        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
}

BB_TEST(top_crypto_sha256_incremental_matches_one_shot) {
    const char* text = "Bitbux ledger opens: postage for a letter, a page, a file";
    size_t len = strlen(text);
    unsigned char whole[SHA256_OUTPUT_SIZE];
    Sha256((const unsigned char*)text, len, whole);

    // Splitting the input at any point must not change the digest, and a
    // hasher is reusable after Final.
    CSha256 hasher;
    for (size_t cut = 0; cut <= len; ++cut) {
        unsigned char parts[SHA256_OUTPUT_SIZE];
        hasher.Update((const unsigned char*)text, cut);
        hasher.Update((const unsigned char*)text + cut, len - cut);
        hasher.Final(parts);
        BB_CHECK(memcmp(whole, parts, sizeof(whole)) == 0);
    }
}

BB_TEST(top_crypto_double_sha256_digest_order) {
    uint256 h = Hash256((const unsigned char*)"abc", 3);
    BB_CHECK_EQUAL_STR(DigestHex(h),
        "4f8b42c22dd3729b519ba6f68d2da7cc5b2d606d05daed5ad5128cc03e6c6358");
    // The number form prints the digest bytes in reverse.
    BB_CHECK_EQUAL_STR(h.GetHex(),
        "58636c3ec08c12d55aedda056d602d5bcca72d8df6a69b519b72d32dc2428b4f");

    unsigned char raw[SHA256_OUTPUT_SIZE];
    Sha256d((const unsigned char*)"abc", 3, raw);
    BB_CHECK(memcmp(raw, h.begin(), sizeof(raw)) == 0);

    unsigned char sum[4];
    Checksum4((const unsigned char*)"", 0, sum);
    BB_CHECK_EQUAL_STR(HexEncode(sum, sizeof(sum)), "5df6e0e2");

    // A tree node hashes the two digests back to back.
    uint256 left = Hash256((const unsigned char*)"l", 1);
    uint256 right = Hash256((const unsigned char*)"r", 1);
    ByteVec both(left.begin(), left.begin() + left.size());
    both.insert(both.end(), right.begin(), right.begin() + right.size());
    BB_CHECK(Hash256Pair(left, right) == Hash256(both));
    BB_CHECK(Hash256Pair(left, right) != Hash256Pair(right, left));
}

BB_TEST(top_crypto_ripemd160_and_hash160) {
    unsigned char out[RIPEMD160_OUTPUT_SIZE];
    Ripemd160((const unsigned char*)"abc", 3, out);
    BB_CHECK_EQUAL_STR(HexEncode(out, sizeof(out)), "8eb208f7e05d987a9b044a8e98c6b087f15a0bfc");
    Ripemd160((const unsigned char*)"", 0, out);
    BB_CHECK_EQUAL_STR(HexEncode(out, sizeof(out)), "9c1185a5c5e9fc54612808977ee8f548b2258d31");

    uint160 id = Hash160((const unsigned char*)"abc", 3);
    BB_CHECK_EQUAL_STR(DigestHex(id), "bb1be98c142444d7a56aa3981c3942a978e4dc33");

    // Hash160 is RIPEMD-160 over the SHA-256 digest.
    unsigned char inner[SHA256_OUTPUT_SIZE];
    Sha256((const unsigned char*)"abc", 3, inner);
    Ripemd160(inner, sizeof(inner), out);
    BB_CHECK(memcmp(out, id.begin(), sizeof(out)) == 0);
}

BB_TEST(top_crypto_sha512_and_hmac_vectors) {
    unsigned char out[HMAC_SHA512_OUTPUT_SIZE];
    Sha512((const unsigned char*)"abc", 3, out);
    BB_CHECK_EQUAL_STR(HexEncode(out, sizeof(out)),
        "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a"
        "2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f");

    // Key of twenty 0x0b bytes, shorter than a block.
    ByteVec shortKey(20, 0x0b);
    const char* text1 = "Hi There";
    HmacSha512(&shortKey[0], shortKey.size(), (const unsigned char*)text1, strlen(text1), out);
    BB_CHECK_EQUAL_STR(HexEncode(out, sizeof(out)),
        "87aa7cdea5ef619d4ff0b4241a1d6cb02379f4e2ce4ec2787ad0b30545e17cde"
        "daa833b7d6b8a702038b274eaea3f4e4be9d914eeb61f1702e696c203a126854");

    const char* key2 = "Jefe";
    const char* text2 = "what do ya want for nothing?";
    HmacSha512((const unsigned char*)key2, strlen(key2),
               (const unsigned char*)text2, strlen(text2), out);
    BB_CHECK_EQUAL_STR(HexEncode(out, sizeof(out)),
        "164b7a7bfcf819e2e395fbe73b56e0a387bd64222e831fd610270cd7ea250554"
        "9758bf75c05a994a6d034f65f8f0e6fdcaeab1a34d4a6b4b636e070a38bce737");

    // A key longer than the block size is hashed first.
    ByteVec longKey(SHA512_BLOCK_SIZE + 3, 0xaa);
    const char* text3 = "Test Using Larger Than Block-Size Key - Hash Key First";
    HmacSha512(&longKey[0], longKey.size(), (const unsigned char*)text3, strlen(text3), out);
    BB_CHECK_EQUAL_STR(HexEncode(out, sizeof(out)),
        "80b24263c7c1a3ebb71493c1dd7be8b49b46d1f41b4aeec1121b013783f8f352"
        "6b56d037e05f2598bd0fd2215d6a1e5295e64f73f63f0aec8b915a985d786598");
}

BB_TEST(top_crypto_key_to_address_chain) {
    CKey key;
    BB_CHECK(!key.IsValid());
    BB_CHECK(key.SetSecret(SecretA()));
    BB_CHECK(key.IsValid());

    CPubKey pubkey = key.GetPubKey();
    BB_CHECK(pubkey.IsValid());
    BB_CHECK(pubkey.IsFullyValid());
    BB_CHECK(pubkey.Raw().size() == PUBKEY_SIZE);
    BB_CHECK_EQUAL_STR(HexEncode(pubkey.Raw()), SECRET_A_PUBKEY_HEX);

    uint160 keyId = pubkey.GetId();
    BB_CHECK_EQUAL_STR(DigestHex(keyId), SECRET_A_KEY_ID_HEX);
    BB_CHECK(keyId == Hash160(pubkey.Raw()));

    const CChainParams& mainParams = ParamsFor(NETWORK_MAIN);
    const CChainParams& regParams = ParamsFor(NETWORK_REGNET);
    std::string mainText = EncodeAddress(keyId, mainParams.m_addressVersion);
    std::string regText = EncodeAddress(keyId, regParams.m_addressVersion);
    BB_CHECK_EQUAL_STR(mainText, SECRET_A_ADDRESS_MAIN);
    BB_CHECK_EQUAL_STR(regText, SECRET_A_ADDRESS_REGNET);

    uint160 decoded;
    BB_CHECK(DecodeAddress(mainText, mainParams.m_addressVersion, decoded));
    BB_CHECK(decoded == keyId);
    uint160 decodedReg;
    BB_CHECK(DecodeAddress(regText, regParams.m_addressVersion, decodedReg));
    BB_CHECK(decodedReg == keyId);

    // An address of one network is not accepted on the other.
    uint160 crossed;
    BB_CHECK(!DecodeAddress(mainText, regParams.m_addressVersion, crossed));
    BB_CHECK(!DecodeAddress(regText, mainParams.m_addressVersion, crossed));

    // The secret survives its own round trip.
    ByteVec secretBack;
    BB_CHECK(key.GetSecret(secretBack));
    BB_CHECK(secretBack == SecretA());
}

BB_TEST(top_crypto_generator_key) {
    CKey key;
    BB_CHECK(key.SetSecret(SecretOne()));
    BB_CHECK_EQUAL_STR(HexEncode(key.GetPubKey().Raw()), GENERATOR_PUBKEY_HEX);
    BB_CHECK_EQUAL_STR(DigestHex(key.GetPubKey().GetId()), GENERATOR_KEY_ID_HEX);

    ByteVec secret = SecretOne();
    unsigned char derived[PUBKEY_SIZE];
    BB_CHECK(EcdsaDerivePubKey(&secret[0], derived));
    BB_CHECK_EQUAL_STR(HexEncode(derived, sizeof(derived)), GENERATOR_PUBKEY_HEX);
    BB_CHECK(EcdsaPubKeyValid(derived));
}

BB_TEST(top_crypto_secret_range) {
    ByteVec zero(SECRET_SIZE, 0);
    ByteVec order = FromHex(GROUP_ORDER_HEX);
    ByteVec belowOrder = FromHex(GROUP_ORDER_MINUS_ONE_HEX);
    ByteVec allOnes(SECRET_SIZE, 0xff);
    BB_CHECK(order.size() == SECRET_SIZE);
    BB_CHECK(belowOrder.size() == SECRET_SIZE);

    BB_CHECK(!EcdsaSecretValid(&zero[0]));
    BB_CHECK(!EcdsaSecretValid(&order[0]));
    BB_CHECK(!EcdsaSecretValid(&allOnes[0]));
    BB_CHECK(EcdsaSecretValid(&belowOrder[0]));

    CKey key;
    BB_CHECK(!key.SetSecret(zero));
    BB_CHECK(!key.SetSecret(order));
    BB_CHECK(!key.SetSecret(allOnes));
    BB_CHECK(!key.SetSecret(ByteVec(SECRET_SIZE - 1, 1)));
    BB_CHECK(!key.SetSecret(ByteVec(SECRET_SIZE + 1, 1)));
    BB_CHECK(!key.SetSecret(ByteVec()));
    BB_CHECK(key.SetSecret(belowOrder));
    BB_CHECK(key.IsValid());

    // The largest secret is the negation of one: same X as the generator,
    // opposite parity.
    std::string expected = GENERATOR_PUBKEY_HEX;
    expected[1] = '3';
    BB_CHECK_EQUAL_STR(HexEncode(key.GetPubKey().Raw()), expected);

    key.Clear();
    BB_CHECK(!key.IsValid());
    ByteVec gone;
    BB_CHECK(!key.GetSecret(gone));
}

BB_TEST(top_crypto_pubkey_validity) {
    BB_CHECK(!CPubKey().IsValid());

    ByteVec good = FromHex(GENERATOR_PUBKEY_HEX);
    BB_CHECK(CPubKey(good).IsValid());
    BB_CHECK(CPubKey(good).IsFullyValid());

    ByteVec badPrefix = good;
    badPrefix[0] = 0x04;
    BB_CHECK(!CPubKey(badPrefix).IsValid());
    BB_CHECK(!CPubKey(badPrefix).IsFullyValid());

    ByteVec shortKey(good.begin(), good.end() - 1);
    BB_CHECK(!CPubKey(shortKey).IsValid());

    // X = 5 has no matching Y on the curve: well formed but not a point.
    ByteVec offCurve(PUBKEY_SIZE, 0);
    offCurve[0] = 0x02;
    offCurve[PUBKEY_SIZE - 1] = 5;
    BB_CHECK(CPubKey(offCurve).IsValid());
    BB_CHECK(!CPubKey(offCurve).IsFullyValid());
    BB_CHECK(!EcdsaPubKeyValid(&offCurve[0]));

    // Stream form round trip.
    CPubKey pubkey(good);
    CDataStream s;
    s << pubkey;
    CPubKey back;
    s >> back;
    BB_CHECK(s.Good());
    BB_CHECK(back == pubkey);
}

BB_TEST(top_crypto_sign_verify_and_tamper) {
    CKey key;
    BB_CHECK(key.SetSecret(SecretA()));
    CPubKey pubkey = key.GetPubKey();
    CKey other;
    BB_CHECK(other.SetSecret(SecretOne()));

    uint256 hash = MessageHash(0);
    ByteVec sig;
    BB_CHECK(key.Sign(hash, sig));
    BB_CHECK(!sig.empty());
    BB_CHECK(sig.size() <= ECDSA_MAX_DER_SIZE);
    BB_CHECK(pubkey.Verify(hash, sig));

    // Another message, another key, or any changed signature byte fails.
    BB_CHECK(!pubkey.Verify(MessageHash(1), sig));
    BB_CHECK(!other.GetPubKey().Verify(hash, sig));
    size_t accepted = 0;
    for (size_t i = 0; i < sig.size(); ++i) {
        ByteVec changed = sig;
        changed[i] ^= 0x01;
        if (pubkey.Verify(hash, changed)) {
            ++accepted;
        }
    }
    BB_CHECK(accepted == 0);

    BB_CHECK(!pubkey.Verify(hash, ByteVec()));
    ByteVec extended = sig;
    extended.push_back(0);
    BB_CHECK(!pubkey.Verify(hash, extended));
    ByteVec shortened(sig.begin(), sig.end() - 1);
    BB_CHECK(!pubkey.Verify(hash, shortened));

    // An invalid key signs nothing.
    CKey empty;
    ByteVec none;
    BB_CHECK(!empty.Sign(hash, none));
}

BB_TEST(top_crypto_reference_signature_verifies) {
    uint256 hash = Hash256((const unsigned char*)SIGNED_TEXT, strlen(SIGNED_TEXT));
    BB_CHECK_EQUAL_STR(DigestHex(hash), SIGNED_TEXT_HASH_HEX);

    CPubKey pubkey(FromHex(SECRET_A_PUBKEY_HEX));
    ByteVec sig = FromHex(REFERENCE_SIGNATURE_HEX);
    BB_CHECK(pubkey.Verify(hash, sig));
    BB_CHECK(!pubkey.Verify(MessageHash(2), sig));

    // The encoding is minimal, so parsing and encoding reproduces it.
    CEcdsaSignature parsed;
    BB_CHECK(parsed.ParseDer(sig));
    BB_CHECK(parsed.IsLowS());
    ByteVec encoded;
    parsed.EncodeDer(encoded);
    BB_CHECK_EQUAL_STR(HexEncode(encoded), REFERENCE_SIGNATURE_HEX);

    BB_CHECK(EcdsaVerify(&pubkey.Raw()[0], hash.begin(), parsed));
}

BB_TEST(top_crypto_signatures_have_low_s) {
    CKey key;
    BB_CHECK(key.SetSecret(SecretA()));
    CPubKey pubkey = key.GetPubKey();

    for (unsigned int round = 0; round < SIGN_ROUNDS; ++round) {
        uint256 hash = MessageHash(round);
        ByteVec der;
        BB_CHECK(key.Sign(hash, der));

        CEcdsaSignature sig;
        BB_CHECK(sig.ParseDer(der));
        BB_CHECK(!sig.IsNull());
        BB_CHECK(sig.IsLowS());

        // The other S value of the same signature is in the upper half;
        // normalising it gives back exactly the signature that was made.
        unsigned char r[ECDSA_SCALAR_SIZE];
        unsigned char lowS[ECDSA_SCALAR_SIZE];
        unsigned char highS[ECDSA_SCALAR_SIZE];
        memcpy(r, sig.R(), sizeof(r));
        memcpy(lowS, sig.S(), sizeof(lowS));
        OrderMinus(lowS, highS);

        CEcdsaSignature twin;
        twin.Set(r, highS);
        BB_CHECK(!twin.IsLowS());
        ByteVec twinDer;
        twin.EncodeDer(twinDer);
        BB_CHECK(twinDer != der);

        BB_CHECK(twin.Normalize());
        BB_CHECK(twin.IsLowS());
        BB_CHECK(memcmp(twin.S(), lowS, sizeof(lowS)) == 0);
        BB_CHECK(memcmp(twin.R(), r, sizeof(r)) == 0);
        BB_CHECK(!twin.Normalize());

        ByteVec normalDer;
        twin.EncodeDer(normalDer);
        BB_CHECK(normalDer == der);
        BB_CHECK(pubkey.Verify(hash, normalDer));

        // A signature that is already low is left alone.
        BB_CHECK(!sig.Normalize());
    }
}

BB_TEST(top_crypto_der_strictness) {
    ByteVec good = FromHex(REFERENCE_SIGNATURE_HEX);
    CEcdsaSignature sig;
    BB_CHECK(sig.ParseDer(good));

    BB_CHECK(!sig.ParseDer(ByteVec()));

    ByteVec trailing = good;
    trailing.push_back(0);
    BB_CHECK(!sig.ParseDer(trailing));

    ByteVec cut(good.begin(), good.end() - 1);
    BB_CHECK(!sig.ParseDer(cut));

    ByteVec wrongTag = good;
    wrongTag[0] = 0x31;
    BB_CHECK(!sig.ParseDer(wrongTag));

    ByteVec wrongLength = good;
    wrongLength[1] = (unsigned char)(wrongLength[1] + 1);
    BB_CHECK(!sig.ParseDer(wrongLength));

    ByteVec wrongIntTag = good;
    wrongIntTag[2] = 0x03;
    BB_CHECK(!sig.ParseDer(wrongIntTag));

    // R of the reference signature starts with a set top bit and therefore
    // carries one zero byte in front. Without it the number would read as
    // negative.
    BB_CHECK(good[3] == ECDSA_SCALAR_SIZE + 1);
    BB_CHECK(good[4] == 0x00);
    ByteVec negativeR;
    negativeR.push_back(0x30);
    negativeR.push_back((unsigned char)(good[1] - 1));
    negativeR.push_back(0x02);
    negativeR.push_back((unsigned char)ECDSA_SCALAR_SIZE);
    negativeR.insert(negativeR.end(), good.begin() + 5, good.end());
    BB_CHECK(!sig.ParseDer(negativeR));

    // Every strict prefix is rejected.
    size_t parsedPrefixes = 0;
    for (size_t len = 0; len < good.size(); ++len) {
        ByteVec prefix(good.begin(), good.begin() + len);
        if (sig.ParseDer(prefix)) {
            ++parsedPrefixes;
        }
    }
    BB_CHECK(parsedPrefixes == 0);

    // Scalars with leading zero bytes still encode minimally and read back.
    unsigned char smallR[ECDSA_SCALAR_SIZE];
    unsigned char smallS[ECDSA_SCALAR_SIZE];
    memset(smallR, 0, sizeof(smallR));
    memset(smallS, 0, sizeof(smallS));
    smallR[ECDSA_SCALAR_SIZE - 1] = 0x7f;
    smallS[ECDSA_SCALAR_SIZE - 1] = 0x80;
    CEcdsaSignature small;
    small.Set(smallR, smallS);
    ByteVec smallDer;
    small.EncodeDer(smallDer);
    BB_CHECK_EQUAL_STR(HexEncode(smallDer), "300702017f02020080");
    CEcdsaSignature smallBack;
    BB_CHECK(smallBack.ParseDer(smallDer));
    BB_CHECK(memcmp(smallBack.R(), smallR, sizeof(smallR)) == 0);
    BB_CHECK(memcmp(smallBack.S(), smallS, sizeof(smallS)) == 0);

    // The same value with a needless zero byte in front is not minimal.
    BB_CHECK(!smallBack.ParseDer(FromHex("30080202007f02020080")));
}

BB_TEST(top_crypto_compact_signature_recovers_key) {
    CKey key;
    BB_CHECK(key.SetSecret(SecretA()));
    CPubKey pubkey = key.GetPubKey();

    for (unsigned int round = 0; round < SIGN_ROUNDS; ++round) {
        uint256 hash = MessageHash(round);
        ByteVec sig;
        BB_CHECK(key.SignCompact(hash, sig));
        BB_CHECK(sig.size() == COMPACT_SIGNATURE_SIZE);
        if (sig.size() != COMPACT_SIGNATURE_SIZE) {
            continue;
        }
        BB_CHECK(sig[0] >= COMPACT_HEADER_MIN);
        BB_CHECK(sig[0] <= COMPACT_HEADER_MAX);

        CPubKey recovered;
        BB_CHECK(recovered.RecoverCompact(hash, sig));
        BB_CHECK(recovered == pubkey);

        // Over another message the same bytes point to another key or to
        // none at all.
        CPubKey elsewhere;
        bool found = elsewhere.RecoverCompact(MessageHash(round + SIGN_ROUNDS), sig);
        BB_CHECK(!found || elsewhere != pubkey);

        // R and S of the compact form make a valid plain signature.
        CEcdsaSignature plain;
        plain.Set(&sig[1], &sig[1 + ECDSA_SCALAR_SIZE]);
        BB_CHECK(plain.IsLowS());
        ByteVec der;
        plain.EncodeDer(der);
        BB_CHECK(pubkey.Verify(hash, der));
    }

    CPubKey none;
    uint256 hash = MessageHash(0);
    BB_CHECK(!none.RecoverCompact(hash, ByteVec()));
    BB_CHECK(!none.RecoverCompact(hash, ByteVec(COMPACT_SIGNATURE_SIZE - 1, 0x20)));
    ByteVec badHeader(COMPACT_SIGNATURE_SIZE, 0x01);
    BB_CHECK(!none.RecoverCompact(hash, badHeader));
}

BB_TEST(top_crypto_low_level_sign_and_recover) {
    ByteVec secret = SecretA();
    ByteVec pubkey = FromHex(SECRET_A_PUBKEY_HEX);
    uint256 hash = MessageHash(5);

    CEcdsaSignature sig;
    int recId = -1;
    BB_CHECK(EcdsaSign(&secret[0], hash.begin(), sig, &recId));
    BB_CHECK(recId >= 0 && recId <= 3);
    BB_CHECK(sig.IsLowS());
    BB_CHECK(EcdsaVerify(&pubkey[0], hash.begin(), sig));

    unsigned char recovered[PUBKEY_SIZE];
    BB_CHECK(EcdsaRecover(hash.begin(), sig, recId, recovered));
    BB_CHECK_EQUAL_STR(HexEncode(recovered, sizeof(recovered)), SECRET_A_PUBKEY_HEX);

    // Signing without asking for the recovery identifier is allowed.
    CEcdsaSignature second;
    BB_CHECK(EcdsaSign(&secret[0], hash.begin(), second, NULL));
    BB_CHECK(EcdsaVerify(&pubkey[0], hash.begin(), second));

    uint256 otherHash = MessageHash(6);
    BB_CHECK(!EcdsaVerify(&pubkey[0], otherHash.begin(), sig));
}

BB_TEST(top_crypto_fresh_keys) {
    CKey a;
    CKey b;
    BB_CHECK(a.MakeNewKey());
    BB_CHECK(b.MakeNewKey());
    BB_CHECK(a.IsValid());
    BB_CHECK(b.IsValid());
    BB_CHECK(a.GetPubKey() != b.GetPubKey());
    BB_CHECK(a.GetPubKey().IsFullyValid());

    uint256 hash = MessageHash(9);
    ByteVec sig;
    BB_CHECK(a.Sign(hash, sig));
    BB_CHECK(a.GetPubKey().Verify(hash, sig));
    BB_CHECK(!b.GetPubKey().Verify(hash, sig));

    // A copy holds the same secret; clearing the copy leaves the original.
    CKey copy(a);
    BB_CHECK(copy.GetPubKey() == a.GetPubKey());
    copy.Clear();
    BB_CHECK(a.IsValid());

    // A secret loaded elsewhere gives the same public key.
    ByteVec secret;
    BB_CHECK(a.GetSecret(secret));
    BB_CHECK(secret.size() == SECRET_SIZE);
    CKey loaded;
    BB_CHECK(loaded.SetSecret(secret));
    BB_CHECK(loaded.GetPubKey() == a.GetPubKey());
}

BB_TEST(top_crypto_random_ranges) {
    const uint64 range = 10;
    const unsigned int draws = 200;
    unsigned char first[32];
    unsigned char second[32];
    BB_CHECK(RandomBytes(first, sizeof(first)));
    BB_CHECK(RandomBytes(second, sizeof(second)));
    BB_CHECK(memcmp(first, second, sizeof(first)) != 0);

    BB_CHECK(RandomRange(0) == 0);
    BB_CHECK(RandomRange(1) == 0);
    unsigned int outside = 0;
    for (unsigned int i = 0; i < draws; ++i) {
        if (RandomRange(range) >= range) {
            ++outside;
        }
    }
    BB_CHECK(outside == 0);
    BB_CHECK(RandomUint256() != RandomUint256());
}
// trim coinbase split
// refactor ban score accounting under load
// clean up OpenSSL RAND seeding
