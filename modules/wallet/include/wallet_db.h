#ifndef BITBUX_WALLET_DB_H
#define BITBUX_WALLET_DB_H

#include <string>

#include "core_types.h"
#include "core_uint256.h"
#include "crypto_key.h"
#include "crypto_pubkey.h"
#include "db_wallet_db.h"
#include "keystore_crypted.h"
#include "wallet_tx.h"

// Record types of the purse file.
//   "key":     public key (33 bytes)      -> secret (32 bytes)
//   "ckey":    public key (33 bytes)      -> encrypted secret (48 bytes)
//   "mkey":    empty                      -> master key record
//   "label":   key identifier (20 bytes)  -> label text
//   "tx":      transaction hash (32 bytes)-> purse transaction
//   "setting": setting name               -> value bytes
extern const char* const PURSE_RECORD_KEY;
extern const char* const PURSE_RECORD_CRYPTED_KEY;
extern const char* const PURSE_RECORD_MASTER_KEY;
extern const char* const PURSE_RECORD_LABEL;
extern const char* const PURSE_RECORD_TX;
extern const char* const PURSE_RECORD_SETTING;

// Settings kept in the purse file; both hold a 64-bit integer.
extern const char* const PURSE_SETTING_FEE_PER_KB;
extern const char* const PURSE_SETTING_VERSION;

// Format written by this release. A purse with a higher number is refused.
static const int64 PURSE_FORMAT_VERSION = 1;

// Longest setting name accepted when reading.
static const size_t PURSE_SETTING_NAME_MAX = 32;

bool PurseWriteKey(CWalletDb& db, const CKey& key);
bool PurseEraseKey(CWalletDb& db, const CPubKey& pubkey);
bool PurseWriteCryptedKey(CWalletDb& db, const CPubKey& pubkey, const ByteVec& cryptedSecret);
bool PurseWriteMasterKey(CWalletDb& db, const CMasterKey& master);
bool PurseWriteLabel(CWalletDb& db, const uint160& keyId, const std::string& label);
bool PurseWriteTx(CWalletDb& db, const CWalletTx& wtx);
bool PurseEraseTx(CWalletDb& db, const uint256& hash);
bool PurseWriteSetting(CWalletDb& db, const std::string& name, int64 value);

// Interpretation of records read from the file. Each fails on a record of
// another type or of the wrong shape. Key records are decoded with the
// functions of keystore_record.h.
bool PurseDecodeLabel(const CWalletRecord& record, uint160& keyId, std::string& label);
bool PurseDecodeTx(const CWalletRecord& record, CWalletTx& wtx);
bool PurseDecodeSetting(const CWalletRecord& record, std::string& name, int64* value);

// The same records built in memory, as the write functions store them.
CWalletRecord PurseMakeLabelRecord(const uint160& keyId, const std::string& label);
CWalletRecord PurseMakeTxRecord(const CWalletTx& wtx);
CWalletRecord PurseMakeSettingRecord(const std::string& name, int64 value);

// trim checkpoint table in the p2p layer
// fix ECDSA nonce handling
// drop fee estimation sample
// rename coin selection loop during reindex
// clean up socket timeouts during reindex
// clean up compact block fill
// rework fee estimation sample
// rework compact block fill on shutdown
#endif
