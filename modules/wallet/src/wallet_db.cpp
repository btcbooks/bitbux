#include "wallet_db.h"

#include "core_data_stream.h"
#include "core_limits.h"
#include "core_serialize.h"
#include "keystore_kdf.h"
#include "keystore_record.h"
#include "util_log.h"
#include "wallet_labels.h"

const char* const PURSE_RECORD_KEY = "key";
const char* const PURSE_RECORD_CRYPTED_KEY = "ckey";
const char* const PURSE_RECORD_MASTER_KEY = "mkey";
const char* const PURSE_RECORD_LABEL = "label";
const char* const PURSE_RECORD_TX = "tx";
const char* const PURSE_RECORD_SETTING = "setting";

const char* const PURSE_SETTING_FEE_PER_KB = "feeperkb";
const char* const PURSE_SETTING_VERSION = "version";

namespace {

// Bytes of a stored 64-bit setting.
const size_t SETTING_VALUE_SIZE = 8;

ByteVec KeyIdBytes(const uint160& keyId) {
    return ByteVec(keyId.begin(), keyId.begin() + keyId.size());
}

ByteVec HashBytes(const uint256& hash) {
    return ByteVec(hash.begin(), hash.begin() + hash.size());
}

bool WriteMadeRecord(CWalletDb& db, const CWalletRecord& record) {
    return db.WriteRecord(record.m_type, record.m_key, record.m_value);
}

}

bool PurseWriteKey(CWalletDb& db, const CKey& key) {
    ByteVec recordKey;
    ByteVec recordValue;
    if (!EncodePlainKeyRecord(key, recordKey, recordValue)) {
        return false;
    }
    bool ok = db.WriteRecord(PURSE_RECORD_KEY, recordKey, recordValue);
    WipeBytes(recordValue);
    if (!ok) {
        return LogError("purse: a key record could not be written");
    }
    return true;
}

bool PurseEraseKey(CWalletDb& db, const CPubKey& pubkey) {
    if (!db.EraseRecord(PURSE_RECORD_KEY, pubkey.Raw())) {
        return LogError("purse: a key record could not be erased");
    }
    return true;
}

bool PurseWriteCryptedKey(CWalletDb& db, const CPubKey& pubkey, const ByteVec& cryptedSecret) {
    ByteVec recordKey;
    ByteVec recordValue;
    if (!EncodeCryptedKeyRecord(pubkey, cryptedSecret, recordKey, recordValue)) {
        return false;
    }
    if (!db.WriteRecord(PURSE_RECORD_CRYPTED_KEY, recordKey, recordValue)) {
        return LogError("purse: an encrypted key record could not be written");
    }
    return true;
}

bool PurseWriteMasterKey(CWalletDb& db, const CMasterKey& master) {
    ByteVec recordValue;
    EncodeMasterKeyRecord(master, recordValue);
    if (!db.WriteRecord(PURSE_RECORD_MASTER_KEY, ByteVec(), recordValue)) {
        return LogError("purse: the master key record could not be written");
    }
    return true;
}

CWalletRecord PurseMakeLabelRecord(const uint160& keyId, const std::string& label) {
    return CWalletRecord(PURSE_RECORD_LABEL, KeyIdBytes(keyId),
                         ByteVec(label.begin(), label.end()));
}

CWalletRecord PurseMakeTxRecord(const CWalletTx& wtx) {
    CDataStream s;
    s << wtx;
    return CWalletRecord(PURSE_RECORD_TX, HashBytes(wtx.GetHash()), s.ToVector());
}

CWalletRecord PurseMakeSettingRecord(const std::string& name, int64 value) {
    CDataStream s;
    s << value;
    return CWalletRecord(PURSE_RECORD_SETTING, ByteVec(name.begin(), name.end()), s.ToVector());
}

bool PurseWriteLabel(CWalletDb& db, const uint160& keyId, const std::string& label) {
    if (!IsValidLabel(label)) {
        return LogError("purse: a malformed label was not written");
    }
    if (!WriteMadeRecord(db, PurseMakeLabelRecord(keyId, label))) {
        return LogError("purse: a label record could not be written");
    }
    return true;
}

bool PurseWriteTx(CWalletDb& db, const CWalletTx& wtx) {
    if (!WriteMadeRecord(db, PurseMakeTxRecord(wtx))) {
        return LogError("purse: transaction %s could not be written",
                        wtx.GetHash().GetHex().c_str());
    }
    return true;
}

bool PurseEraseTx(CWalletDb& db, const uint256& hash) {
    if (!db.EraseRecord(PURSE_RECORD_TX, HashBytes(hash))) {
        return LogError("purse: transaction %s could not be erased", hash.GetHex().c_str());
    }
    return true;
}

bool PurseWriteSetting(CWalletDb& db, const std::string& name, int64 value) {
    if (name.empty() || name.size() > PURSE_SETTING_NAME_MAX) {
        return LogError("purse: a setting with a malformed name was not written");
    }
    if (!WriteMadeRecord(db, PurseMakeSettingRecord(name, value))) {
        return LogError("purse: setting %s could not be written", name.c_str());
    }
    return true;
}

bool PurseDecodeLabel(const CWalletRecord& record, uint160& keyId, std::string& label) {
    keyId.SetNull();
    label.clear();
    if (record.m_type != PURSE_RECORD_LABEL || record.m_key.size() != keyId.size()) {
        return LogError("purse: a label record with a key of %u bytes is malformed",
                        (unsigned int)record.m_key.size());
    }
    std::string text(record.m_value.begin(), record.m_value.end());
    if (!IsValidLabel(text)) {
        return LogError("purse: a label record holds text that is not a label");
    }
    for (unsigned int i = 0; i < keyId.size(); i++) {
        keyId.begin()[i] = record.m_key[i];
    }
    label = text;
    return true;
}

bool PurseDecodeTx(const CWalletRecord& record, CWalletTx& wtx) {
    uint256 hash;
    if (record.m_type != PURSE_RECORD_TX || record.m_key.size() != hash.size()) {
        return LogError("purse: a transaction record with a key of %u bytes is malformed",
                        (unsigned int)record.m_key.size());
    }
    CDataStream s(record.m_value);
    s >> wtx;
    if (!s.Good() || !s.Empty()) {
        wtx = CWalletTx();
        return LogError("purse: a transaction record of %u bytes does not parse",
                        (unsigned int)record.m_value.size());
    }
    // The record must be filed under the hash of what it holds.
    if (HashBytes(wtx.GetHash()) != record.m_key) {
        wtx = CWalletTx();
        return LogError("purse: a transaction record is stored under the wrong hash");
    }
    return true;
}

bool PurseDecodeSetting(const CWalletRecord& record, std::string& name, int64* value) {
    name.clear();
    if (record.m_type != PURSE_RECORD_SETTING || record.m_key.empty() ||
        record.m_key.size() > PURSE_SETTING_NAME_MAX ||
        record.m_value.size() != SETTING_VALUE_SIZE || value == NULL) {
        return LogError("purse: a setting record of %u + %u bytes is malformed",
                        (unsigned int)record.m_key.size(), (unsigned int)record.m_value.size());
    }
    CDataStream s(record.m_value);
    int64 parsed = 0;
    s >> parsed;
    if (!s.Good()) {
        return LogError("purse: the value of a setting record does not parse");
    }
    name.assign(record.m_key.begin(), record.m_key.end());
    *value = parsed;
    return true;
}
// tidy miner policy check
// clarify wallet key encryption for older peers
