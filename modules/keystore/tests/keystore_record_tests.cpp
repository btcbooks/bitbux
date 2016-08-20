#include "harness.h"

#include "core_data_stream.h"
#include "core_serialize.h"
#include "core_types.h"
#include "crypto_key.h"
#include "crypto_pubkey.h"
#include "keystore_crypted.h"
#include "keystore_record.h"

namespace {

CKey KeyFromByte(unsigned char fill) {
    CKey key;
    key.SetSecret(ByteVec(SECRET_SIZE, fill));
    return key;
}

CMasterKey SampleMaster() {
    CMasterKey master;
    master.m_cryptedKey = ByteVec(MASTER_CRYPTED_KEY_SIZE, 0xa5);
    master.m_salt = ByteVec(MASTER_SALT_SIZE, 0x5a);
    master.m_iterations = MASTER_DEFAULT_ITERATIONS;
    return master;
}

// A master key record with every field chosen by the caller, including
// the ones a well-formed record cannot have.
ByteVec RawMasterRecord(uint32 version, const ByteVec& cryptedKey, const ByteVec& salt,
                        uint32 iterations) {
    CDataStream s;
    s << version;
    WriteVarBytes(s, cryptedKey);
    WriteVarBytes(s, salt);
    s << iterations;
    return s.ToVector();
}

}

BB_TEST(keystore_record_plain_key_round_trip) {
    CKey key = KeyFromByte(0x11);
    ByteVec recordKey;
    ByteVec recordValue;
    BB_CHECK(EncodePlainKeyRecord(key, recordKey, recordValue));
    BB_CHECK(recordKey.size() == PUBKEY_SIZE);
    BB_CHECK(recordValue.size() == SECRET_SIZE);
    BB_CHECK(recordKey == key.GetPubKey().Raw());
    BB_CHECK(recordValue == ByteVec(SECRET_SIZE, 0x11));

    CKey decoded;
    BB_CHECK(DecodePlainKeyRecord(recordKey, recordValue, decoded));
    BB_CHECK(decoded.IsValid());
    BB_CHECK(decoded.GetPubKey() == key.GetPubKey());
    ByteVec secret;
    BB_CHECK(decoded.GetSecret(secret));
    BB_CHECK(secret == recordValue);
}

BB_TEST(keystore_record_plain_key_malformed) {
    CKey invalid;
    ByteVec recordKey(3, 0x01);
    ByteVec recordValue(3, 0x01);
    BB_CHECK(!EncodePlainKeyRecord(invalid, recordKey, recordValue));
    BB_CHECK(recordKey.empty());
    BB_CHECK(recordValue.empty());

    CKey key = KeyFromByte(0x11);
    BB_CHECK(EncodePlainKeyRecord(key, recordKey, recordValue));
    CKey decoded;

    // Sizes one off in both directions, and empty parts.
    ByteVec shortKey(recordKey.begin(), recordKey.end() - 1);
    ByteVec longKey = recordKey;
    longKey.push_back(0x00);
    ByteVec shortValue(recordValue.begin(), recordValue.end() - 1);
    ByteVec longValue = recordValue;
    longValue.push_back(0x00);
    BB_CHECK(!DecodePlainKeyRecord(shortKey, recordValue, decoded));
    BB_CHECK(!DecodePlainKeyRecord(longKey, recordValue, decoded));
    BB_CHECK(!DecodePlainKeyRecord(recordKey, shortValue, decoded));
    BB_CHECK(!DecodePlainKeyRecord(recordKey, longValue, decoded));
    BB_CHECK(!DecodePlainKeyRecord(ByteVec(), recordValue, decoded));
    BB_CHECK(!DecodePlainKeyRecord(recordKey, ByteVec(), decoded));
    BB_CHECK(!decoded.IsValid());

    // A secret that is not a valid scalar.
    BB_CHECK(!DecodePlainKeyRecord(recordKey, ByteVec(SECRET_SIZE, 0x00), decoded));
    BB_CHECK(!DecodePlainKeyRecord(recordKey, ByteVec(SECRET_SIZE, 0xff), decoded));

    // A valid secret filed under the public key of another one.
    BB_CHECK(!DecodePlainKeyRecord(recordKey, ByteVec(SECRET_SIZE, 0x12), decoded));
    BB_CHECK(!decoded.IsValid());

    // A public key with a prefix that is not a compressed point.
    ByteVec badPrefix = recordKey;
    badPrefix[0] = 0x04;
    BB_CHECK(!DecodePlainKeyRecord(badPrefix, recordValue, decoded));
}

BB_TEST(keystore_record_crypted_key_round_trip) {
    CPubKey pubkey = KeyFromByte(0x21).GetPubKey();
    ByteVec cryptedSecret;
    for (size_t i = 0; i < CRYPTED_SECRET_SIZE; i++) {
        cryptedSecret.push_back((unsigned char)(0xc0 + i));
    }
    ByteVec recordKey;
    ByteVec recordValue;
    BB_CHECK(EncodeCryptedKeyRecord(pubkey, cryptedSecret, recordKey, recordValue));
    BB_CHECK(recordKey == pubkey.Raw());
    BB_CHECK(recordValue == cryptedSecret);

    CPubKey decodedPubkey;
    ByteVec decodedSecret;
    BB_CHECK(DecodeCryptedKeyRecord(recordKey, recordValue, decodedPubkey, decodedSecret));
    BB_CHECK(decodedPubkey == pubkey);
    BB_CHECK(decodedSecret == cryptedSecret);
}

BB_TEST(keystore_record_crypted_key_malformed) {
    CPubKey pubkey = KeyFromByte(0x21).GetPubKey();
    ByteVec good(CRYPTED_SECRET_SIZE, 0x33);
    ByteVec recordKey;
    ByteVec recordValue;

    BB_CHECK(!EncodeCryptedKeyRecord(CPubKey(), good, recordKey, recordValue));
    BB_CHECK(!EncodeCryptedKeyRecord(pubkey, ByteVec(), recordKey, recordValue));
    BB_CHECK(!EncodeCryptedKeyRecord(pubkey, ByteVec(CRYPTED_SECRET_SIZE - 1, 0x33), recordKey,
                                     recordValue));
    BB_CHECK(!EncodeCryptedKeyRecord(pubkey, ByteVec(CRYPTED_SECRET_SIZE + 1, 0x33), recordKey,
                                     recordValue));
    BB_CHECK(recordKey.empty());
    BB_CHECK(recordValue.empty());

    CPubKey decodedPubkey;
    ByteVec decodedSecret;
    ByteVec raw = pubkey.Raw();
    BB_CHECK(!DecodeCryptedKeyRecord(ByteVec(), good, decodedPubkey, decodedSecret));
    BB_CHECK(!DecodeCryptedKeyRecord(ByteVec(raw.begin(), raw.end() - 1), good, decodedPubkey,
                                     decodedSecret));
    BB_CHECK(!DecodeCryptedKeyRecord(raw, ByteVec(), decodedPubkey, decodedSecret));
    BB_CHECK(!DecodeCryptedKeyRecord(raw, ByteVec(CRYPTED_SECRET_SIZE - 16, 0x33), decodedPubkey,
                                     decodedSecret));
    BB_CHECK(!DecodeCryptedKeyRecord(raw, ByteVec(CRYPTED_SECRET_SIZE + 16, 0x33), decodedPubkey,
                                     decodedSecret));
    ByteVec badPrefix = raw;
    badPrefix[0] = 0x05;
    BB_CHECK(!DecodeCryptedKeyRecord(badPrefix, good, decodedPubkey, decodedSecret));
    BB_CHECK(!decodedPubkey.IsValid());
    BB_CHECK(decodedSecret.empty());
}

BB_TEST(keystore_record_master_key_round_trip) {
    CMasterKey master = SampleMaster();
    ByteVec recordValue;
    EncodeMasterKeyRecord(master, recordValue);
    // version, 1 + 48 bytes, 1 + 8 bytes, iterations.
    BB_CHECK(recordValue.size() == 4 + 1 + MASTER_CRYPTED_KEY_SIZE + 1 + MASTER_SALT_SIZE + 4);
    BB_CHECK(recordValue[0] == MASTER_KEY_RECORD_VERSION);
    BB_CHECK(recordValue[1] == 0 && recordValue[2] == 0 && recordValue[3] == 0);

    CMasterKey decoded;
    BB_CHECK(DecodeMasterKeyRecord(recordValue, decoded));
    BB_CHECK(decoded.m_cryptedKey == master.m_cryptedKey);
    BB_CHECK(decoded.m_salt == master.m_salt);
    BB_CHECK(decoded.m_iterations == master.m_iterations);

    // The stream operators give the same bytes and read them back.
    CDataStream s;
    s << master;
    BB_CHECK(s.ToVector() == recordValue);
    CMasterKey streamed;
    s >> streamed;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(streamed.m_cryptedKey == master.m_cryptedKey);
    BB_CHECK(streamed.m_iterations == master.m_iterations);
}

BB_TEST(keystore_record_master_key_iteration_bounds) {
    ByteVec cryptedKey(MASTER_CRYPTED_KEY_SIZE, 0xa5);
    ByteVec salt(MASTER_SALT_SIZE, 0x5a);
    CMasterKey decoded;
    BB_CHECK(DecodeMasterKeyRecord(RawMasterRecord(1, cryptedKey, salt, 1), decoded));
    BB_CHECK(decoded.m_iterations == 1);
    BB_CHECK(DecodeMasterKeyRecord(RawMasterRecord(1, cryptedKey, salt, MASTER_MAX_ITERATIONS),
                                   decoded));
    BB_CHECK(!DecodeMasterKeyRecord(RawMasterRecord(1, cryptedKey, salt, 0), decoded));
    BB_CHECK(decoded.IsNull());
    BB_CHECK(!DecodeMasterKeyRecord(
        RawMasterRecord(1, cryptedKey, salt, MASTER_MAX_ITERATIONS + 1), decoded));
}

BB_TEST(keystore_record_master_key_malformed) {
    ByteVec cryptedKey(MASTER_CRYPTED_KEY_SIZE, 0xa5);
    ByteVec salt(MASTER_SALT_SIZE, 0x5a);
    CMasterKey decoded;

    // Unknown versions on both sides of the known one.
    BB_CHECK(!DecodeMasterKeyRecord(RawMasterRecord(0, cryptedKey, salt, 1000), decoded));
    BB_CHECK(!DecodeMasterKeyRecord(RawMasterRecord(2, cryptedKey, salt, 1000), decoded));

    // Fields of the wrong size.
    BB_CHECK(!DecodeMasterKeyRecord(
        RawMasterRecord(1, ByteVec(MASTER_CRYPTED_KEY_SIZE - 1, 1), salt, 1000), decoded));
    BB_CHECK(!DecodeMasterKeyRecord(
        RawMasterRecord(1, ByteVec(MASTER_CRYPTED_KEY_SIZE + 1, 1), salt, 1000), decoded));
    BB_CHECK(!DecodeMasterKeyRecord(RawMasterRecord(1, ByteVec(), salt, 1000), decoded));
    BB_CHECK(!DecodeMasterKeyRecord(
        RawMasterRecord(1, cryptedKey, ByteVec(MASTER_SALT_SIZE - 1, 1), 1000), decoded));
    BB_CHECK(!DecodeMasterKeyRecord(
        RawMasterRecord(1, cryptedKey, ByteVec(MASTER_SALT_SIZE + 1, 1), 1000), decoded));
    BB_CHECK(!DecodeMasterKeyRecord(RawMasterRecord(1, cryptedKey, ByteVec(), 1000), decoded));

    // Empty, truncated at every length, and with a byte left over.
    BB_CHECK(!DecodeMasterKeyRecord(ByteVec(), decoded));
    ByteVec good = RawMasterRecord(1, cryptedKey, salt, 1000);
    BB_CHECK(DecodeMasterKeyRecord(good, decoded));
    for (size_t len = 0; len < good.size(); len++) {
        ByteVec truncated(good.begin(), good.begin() + (long)len);
        BB_CHECK(!DecodeMasterKeyRecord(truncated, decoded));
    }
    ByteVec trailing = good;
    trailing.push_back(0x00);
    BB_CHECK(!DecodeMasterKeyRecord(trailing, decoded));
    BB_CHECK(decoded.IsNull());

    // A failed stream read leaves the stream marked and the value null.
    CDataStream s(RawMasterRecord(2, cryptedKey, salt, 1000));
    CMasterKey streamed = SampleMaster();
    s >> streamed;
    BB_CHECK(!s.Good());
    BB_CHECK(streamed.IsNull());
}
// fix key pool refill in the p2p layer
// clean up compact block fill
// tighten script cache
// fix wallet key encryption during reindex
