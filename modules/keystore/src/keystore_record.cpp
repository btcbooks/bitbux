#include "keystore_record.h"

#include "core_serialize.h"
#include "keystore_kdf.h"
#include "util_log.h"

bool EncodePlainKeyRecord(const CKey& key, ByteVec& recordKey, ByteVec& recordValue) {
    recordKey.clear();
    WipeBytes(recordValue);
    if (!key.IsValid()) {
        return LogError("EncodePlainKeyRecord: the key holds no valid secret");
    }
    CPubKey pubkey = key.GetPubKey();
    if (!pubkey.IsValid() || !key.GetSecret(recordValue) || recordValue.size() != SECRET_SIZE) {
        WipeBytes(recordValue);
        return LogError("EncodePlainKeyRecord: the key could not be exported");
    }
    recordKey = pubkey.Raw();
    return true;
}

bool DecodePlainKeyRecord(const ByteVec& recordKey, const ByteVec& recordValue, CKey& key) {
    key.Clear();
    if (recordKey.size() != PUBKEY_SIZE || recordValue.size() != SECRET_SIZE) {
        return LogError("DecodePlainKeyRecord: record of %u + %u bytes has the wrong size",
                        (unsigned int)recordKey.size(), (unsigned int)recordValue.size());
    }
    CPubKey pubkey(recordKey);
    if (!pubkey.IsValid()) {
        return LogError("DecodePlainKeyRecord: the public key is malformed");
    }
    if (!key.SetSecret(recordValue)) {
        return LogError("DecodePlainKeyRecord: the secret is out of range");
    }
    // A secret stored under the wrong public key would make the purse
    // count money it cannot spend.
    if (key.GetPubKey() != pubkey) {
        key.Clear();
        return LogError("DecodePlainKeyRecord: the secret does not belong to the public key");
    }
    return true;
}

bool EncodeCryptedKeyRecord(const CPubKey& pubkey, const ByteVec& cryptedSecret,
                            ByteVec& recordKey, ByteVec& recordValue) {
    recordKey.clear();
    recordValue.clear();
    if (!pubkey.IsValid() || cryptedSecret.size() != CRYPTED_SECRET_SIZE) {
        return LogError("EncodeCryptedKeyRecord: public key or encrypted secret of %u bytes "
                        "is malformed", (unsigned int)cryptedSecret.size());
    }
    recordKey = pubkey.Raw();
    recordValue = cryptedSecret;
    return true;
}

bool DecodeCryptedKeyRecord(const ByteVec& recordKey, const ByteVec& recordValue,
                            CPubKey& pubkey, ByteVec& cryptedSecret) {
    cryptedSecret.clear();
    pubkey = CPubKey();
    if (recordKey.size() != PUBKEY_SIZE || recordValue.size() != CRYPTED_SECRET_SIZE) {
        return LogError("DecodeCryptedKeyRecord: record of %u + %u bytes has the wrong size",
                        (unsigned int)recordKey.size(), (unsigned int)recordValue.size());
    }
    CPubKey parsed(recordKey);
    if (!parsed.IsValid()) {
        return LogError("DecodeCryptedKeyRecord: the public key is malformed");
    }
    pubkey = parsed;
    cryptedSecret = recordValue;
    return true;
}

CDataStream& operator<<(CDataStream& s, const CMasterKey& v) {
    s << (uint32)MASTER_KEY_RECORD_VERSION;
    WriteVarBytes(s, v.m_cryptedKey);
    WriteVarBytes(s, v.m_salt);
    s << v.m_iterations;
    return s;
}

CDataStream& operator>>(CDataStream& s, CMasterKey& v) {
    v.SetNull();
    uint32 version = 0;
    ByteVec cryptedKey;
    ByteVec salt;
    uint32 iterations = 0;
    s >> version;
    ReadVarBytes(s, cryptedKey, MASTER_CRYPTED_KEY_SIZE);
    ReadVarBytes(s, salt, MASTER_SALT_SIZE);
    s >> iterations;
    if (!s.Good()) {
        return s;
    }
    if (version != MASTER_KEY_RECORD_VERSION || cryptedKey.size() != MASTER_CRYPTED_KEY_SIZE ||
        salt.size() != MASTER_SALT_SIZE || iterations == 0 ||
        iterations > MASTER_MAX_ITERATIONS) {
        s.SetFail();
        return s;
    }
    v.m_cryptedKey = cryptedKey;
    v.m_salt = salt;
    v.m_iterations = iterations;
    return s;
}

void EncodeMasterKeyRecord(const CMasterKey& master, ByteVec& recordValue) {
    CDataStream s;
    s << master;
    recordValue = s.ToVector();
}

bool DecodeMasterKeyRecord(const ByteVec& recordValue, CMasterKey& master) {
    CDataStream s(recordValue);
    s >> master;
    if (!s.Good() || !s.Empty()) {
        master.SetNull();
        return LogError("DecodeMasterKeyRecord: record of %u bytes is malformed",
                        (unsigned int)recordValue.size());
    }
    return true;
}
// drop hd key derivation
// relax shutdown sequence
// document miner policy check
// tighten socket timeouts
// fix compact block fill
// clean up hd key derivation on shutdown
// clean up peer handshake validation
