#include "harness.h"

#include "crypto_key.h"
#include "crypto_pubkey.h"
#include "encoding_hex.h"

BB_TEST(crypto_key_secret_one_gives_generator) {
    ByteVec secret(SECRET_SIZE, 0);
    secret[SECRET_SIZE - 1] = 1;
    CKey key;
    BB_CHECK(key.SetSecret(secret));
    BB_CHECK_EQUAL_STR(HexEncode(key.GetPubKey().Raw()),
        "0279be667ef9dcbbac55a06295ce870b07029bfcdb2dce28d959f2815b16f81798");
}

BB_TEST(crypto_key_rejects_bad_secrets) {
    CKey key;
    BB_CHECK(!key.SetSecret(ByteVec(SECRET_SIZE, 0)));
    BB_CHECK(!key.SetSecret(ByteVec(SECRET_SIZE, 0xff)));
    BB_CHECK(!key.SetSecret(ByteVec(SECRET_SIZE - 1, 1)));
    BB_CHECK(!key.SetSecret(ByteVec(SECRET_SIZE + 1, 1)));
    BB_CHECK(!key.IsValid());
}

BB_TEST(crypto_key_sign_verify_and_tamper) {
    CKey key;
    BB_CHECK(key.MakeNewKey());
    CPubKey pubkey = key.GetPubKey();
    BB_CHECK(pubkey.IsFullyValid());
    uint256 hash(12345);
    ByteVec sig;
    BB_CHECK(key.Sign(hash, sig));
    BB_CHECK(pubkey.Verify(hash, sig));
    BB_CHECK(!pubkey.Verify(uint256(12346), sig));
    sig[sig.size() - 1] ^= 1;
    BB_CHECK(!pubkey.Verify(hash, sig));
    BB_CHECK(!pubkey.Verify(hash, ByteVec()));
}

BB_TEST(crypto_key_compact_signature_recovers_key) {
    CKey key;
    BB_CHECK(key.MakeNewKey());
    uint256 hash(987654321);
    ByteVec sig;
    BB_CHECK(key.SignCompact(hash, sig));
    BB_CHECK(sig.size() == COMPACT_SIGNATURE_SIZE);
    CPubKey recovered;
    BB_CHECK(recovered.RecoverCompact(hash, sig));
    BB_CHECK(recovered == key.GetPubKey());
    BB_CHECK(!recovered.RecoverCompact(hash, ByteVec(COMPACT_SIGNATURE_SIZE - 1, 0)));
}

BB_TEST(crypto_key_clear_wipes) {
    CKey key;
    BB_CHECK(key.MakeNewKey());
    key.Clear();
    BB_CHECK(!key.IsValid());
    ByteVec secret;
    BB_CHECK(!key.GetSecret(secret));
}
// consolidate tx relay filter
// tighten txmempool trim
// rework OpenSSL RAND seeding
// simplify ECDSA nonce handling in the p2p layer
// clarify addr relay during reindex
// inline RPC error codes
