#include "wallet_wallet.h"

#include "chain_state.h"
#include "core_amount.h"
#include "db_env.h"
#include "keystore_kdf.h"
#include "keystore_record.h"
#include "script_standard.h"
#include "tx_fee.h"
#include "util_log.h"
#include "util_signal.h"
#include "util_time.h"
#include "wallet_db.h"
#include "wallet_labels.h"

const char* const DEFAULT_PURSE_FILE = "purse.dat";

namespace {

CCriticalSection g_walletPointerLock;
CWallet* g_wallet = NULL;

// Reports a failure both ways: to the caller and to the journal.
bool LoadFailure(std::string* error, const std::string& text) {
    if (error != NULL) {
        *error = text;
    }
    return LogError("purse: %s", text.c_str());
}

}

CWalletTxInfo::CWalletTxInfo()
    : m_time(0), m_credit(0), m_debit(0), m_fee(0), m_height(WALLET_TX_UNCONFIRMED),
      m_coinbase(false) {
}

CWallet::CWallet()
    : m_loaded(false), m_new(false), m_feePerKb(MIN_FEE_PER_KB), m_relockTime(0) {
}

CWallet::~CWallet() {
    Close();
}

void CWallet::ResetState() {
    m_txs.clear();
    m_labels.clear();
    m_masterRecord.SetNull();
    m_feePerKb = MIN_FEE_PER_KB;
    m_relockTime = 0;
    m_new = false;

    CScopedLock keyLock(m_keyLock);
    ClearPlainKeys();
    m_cryptedKeys.clear();
    WipeBytes(m_masterKey);
    m_crypted = false;
}

bool CWallet::ApplyRecords(const std::vector<CWalletRecord>& records, std::string* error) {
    unsigned int skipped = 0;

    // The order of the records in the file follows their type names, so
    // the kinds are taken one after another: the master key decides how
    // key records are to be read, and keys must be known before the
    // transactions are examined.
    bool haveMaster = false;
    for (size_t i = 0; i < records.size(); i++) {
        if (records[i].m_type != PURSE_RECORD_MASTER_KEY) {
            continue;
        }
        if (haveMaster || !records[i].m_key.empty() ||
            !DecodeMasterKeyRecord(records[i].m_value, m_masterRecord)) {
            return LoadFailure(error, "the master key record of the purse is damaged");
        }
        haveMaster = true;
    }
    if (haveMaster) {
        // Encrypted from here on, and locked until the passphrase is given.
        CScopedLock keyLock(m_keyLock);
        m_crypted = true;
    }

    unsigned int cryptedKeys = 0;
    for (size_t i = 0; i < records.size(); i++) {
        if (records[i].m_type != PURSE_RECORD_CRYPTED_KEY) {
            continue;
        }
        CPubKey pubkey;
        ByteVec cryptedSecret;
        if (!DecodeCryptedKeyRecord(records[i].m_key, records[i].m_value, pubkey, cryptedSecret) ||
            !AddCryptedKey(pubkey, cryptedSecret)) {
            LogPrintf("purse: an encrypted key record was skipped");
            skipped++;
            continue;
        }
        cryptedKeys++;
    }
    if (cryptedKeys > 0 && !haveMaster) {
        return LoadFailure(error, "the purse holds encrypted keys but no master key record");
    }

    for (size_t i = 0; i < records.size(); i++) {
        if (records[i].m_type != PURSE_RECORD_KEY) {
            continue;
        }
        if (haveMaster) {
            LogPrintf("purse: a clear key record in an encrypted purse was skipped");
            skipped++;
            continue;
        }
        CKey key;
        if (!DecodePlainKeyRecord(records[i].m_key, records[i].m_value, key) ||
            !CBasicKeyStore::AddKey(key)) {
            LogPrintf("purse: a key record was skipped");
            skipped++;
        }
    }

    for (size_t i = 0; i < records.size(); i++) {
        const CWalletRecord& record = records[i];
        if (record.m_type == PURSE_RECORD_LABEL) {
            uint160 keyId;
            std::string label;
            if (!PurseDecodeLabel(record, keyId, label)) {
                skipped++;
                continue;
            }
            m_labels[keyId] = label;
        } else if (record.m_type == PURSE_RECORD_TX) {
            CWalletTx wtx;
            if (!PurseDecodeTx(record, wtx)) {
                skipped++;
                continue;
            }
            m_txs[wtx.GetHash()] = wtx;
        } else if (record.m_type == PURSE_RECORD_SETTING) {
            std::string name;
            int64 value = 0;
            if (!PurseDecodeSetting(record, name, &value)) {
                skipped++;
                continue;
            }
            if (name == PURSE_SETTING_VERSION) {
                if (value > PURSE_FORMAT_VERSION) {
                    return LoadFailure(error, "the purse was written by a newer release");
                }
            } else if (name == PURSE_SETTING_FEE_PER_KB) {
                if (value >= 0 && MoneyRange(value)) {
                    m_feePerKb = value;
                } else {
                    LogPrintf("purse: the stored fee rate is out of range, using the default");
                }
            } else {
                LogDebug("purse", "unknown setting %s ignored", name.c_str());
            }
        } else if (record.m_type != PURSE_RECORD_KEY &&
                   record.m_type != PURSE_RECORD_CRYPTED_KEY &&
                   record.m_type != PURSE_RECORD_MASTER_KEY) {
            LogPrintf("purse: a record of unknown type %s was skipped", record.m_type.c_str());
            skipped++;
        }
    }

    // The flags in the transaction records may lag behind; the inputs of
    // the purse transactions are the authority.
    RecomputeSpent();

    if (skipped > 0) {
        LogPrintf("purse: %u records could not be used", skipped);
    }
    return true;
}

bool CWallet::Load(const std::string& fileName, std::string* error) {
    CScopedLock lock(m_walletLock);
    if (m_loaded) {
        return LoadFailure(error, "the purse is already loaded");
    }
    if (fileName.empty()) {
        return LoadFailure(error, "no purse file name was given");
    }
    if (!GetDbEnv().IsOpen()) {
        return LoadFailure(error, "the database environment is not open");
    }
    if (!m_db.Open(fileName)) {
        return LoadFailure(error, "the purse file " + fileName + " could not be opened");
    }

    std::vector<CWalletRecord> records;
    if (!m_db.LoadRecords(records)) {
        m_db.Close();
        return LoadFailure(error, "the purse file " + fileName + " could not be read");
    }

    ResetState();
    bool isNew = records.empty();
    bool applied = ApplyRecords(records, error);
    for (size_t i = 0; i < records.size(); i++) {
        // Clear secrets must not linger in freed memory.
        if (records[i].m_type == PURSE_RECORD_KEY) {
            WipeBytes(records[i].m_value);
        }
    }
    if (!applied) {
        ResetState();
        m_db.Close();
        return false;
    }

    m_loaded = true;
    m_new = isNew;
    if (isNew) {
        CPubKey firstKey;
        if (!PurseWriteSetting(m_db, PURSE_SETTING_VERSION, PURSE_FORMAT_VERSION) ||
            !PurseWriteSetting(m_db, PURSE_SETTING_FEE_PER_KB, m_feePerKb) ||
            !GetNewKey("", firstKey)) {
            m_loaded = false;
            ResetState();
            m_db.Close();
            return LoadFailure(error, "the new purse " + fileName + " could not be set up");
        }
        m_db.Sync();
    }

    LogPrintf("purse %s loaded: %u keys, %u transactions%s%s", fileName.c_str(), KeyCount(),
              (unsigned int)m_txs.size(), IsCrypted() ? ", encrypted" : "",
              isNew ? ", newly created" : "");
    return true;
}

void CWallet::Close() {
    CScopedLock lock(m_walletLock);
    if (!m_loaded) {
        return;
    }
    if (!m_db.Sync()) {
        LogPrintf("purse: the purse file could not be flushed while closing");
    }
    m_db.Close();
    ResetState();
    m_loaded = false;
    LogPrintf("purse closed");
}

bool CWallet::IsLoaded() const {
    CScopedLock lock(m_walletLock);
    return m_loaded;
}

bool CWallet::IsNew() const {
    CScopedLock lock(m_walletLock);
    return m_new;
}

void CWallet::ForgetKey(const uint160& keyId) {
    CScopedLock keyLock(m_keyLock);
    std::map<uint160, CKey>::iterator it = m_keys.find(keyId);
    if (it != m_keys.end()) {
        it->second.Clear();
        m_keys.erase(it);
    }
    m_cryptedKeys.erase(keyId);
}

bool CWallet::StoreNewKey(const CKey& key, const std::string& label) {
    CPubKey pubkey = key.GetPubKey();
    if (!key.IsValid() || !pubkey.IsValid()) {
        return LogError("purse: a key without a valid secret cannot be stored");
    }
    uint160 keyId = pubkey.GetId();
    if (HaveKey(keyId)) {
        // Importing a key twice only renames it.
        LogPrintf("purse: key %s is already in the purse", keyId.GetHex().c_str());
        return SetLabel(keyId, label);
    }
    if (!AddKey(key)) {
        return false;
    }

    // Key and label go to the file together or not at all.
    if (!m_db.TxnBegin()) {
        ForgetKey(keyId);
        return LogError("purse: no database transaction for storing a key");
    }
    bool ok = false;
    if (IsCrypted()) {
        ByteVec cryptedSecret;
        ok = GetCryptedSecret(keyId, cryptedSecret) &&
             PurseWriteCryptedKey(m_db, pubkey, cryptedSecret);
    } else {
        ok = PurseWriteKey(m_db, key);
    }
    ok = ok && PurseWriteLabel(m_db, keyId, label);
    if (ok) {
        ok = m_db.TxnCommit();
    } else {
        m_db.TxnAbort();
    }
    if (!ok) {
        ForgetKey(keyId);
        return LogError("purse: key %s could not be stored", keyId.GetHex().c_str());
    }
    m_labels[keyId] = label;
    return true;
}

bool CWallet::GetNewKey(const std::string& label, CPubKey& pubkey) {
    CScopedLock lock(m_walletLock);
    pubkey = CPubKey();
    if (!m_loaded) {
        return LogError("purse: a key was requested before the purse is loaded");
    }
    if (IsLocked()) {
        return LogError("purse: a key cannot be created while the purse is locked");
    }
    if (!IsValidLabel(label)) {
        return LogError("purse: the label is too long or holds unprintable characters");
    }
    CKey key;
    if (!key.MakeNewKey()) {
        return LogError("purse: a new key could not be generated");
    }
    if (!StoreNewKey(key, label)) {
        return false;
    }
    pubkey = key.GetPubKey();
    return true;
}

unsigned int CWallet::KeyCount() const {
    std::vector<uint160> ids;
    GetKeyIds(ids);
    return (unsigned int)ids.size();
}

bool CWallet::ImportSecret(const ByteVec& secret, const std::string& label) {
    CScopedLock lock(m_walletLock);
    if (!m_loaded) {
        return LogError("purse: a secret cannot be imported before the purse is loaded");
    }
    if (IsLocked()) {
        return LogError("purse: a secret cannot be imported while the purse is locked");
    }
    if (!IsValidLabel(label)) {
        return LogError("purse: the label is too long or holds unprintable characters");
    }
    CKey key;
    if (!key.SetSecret(secret)) {
        return LogError("purse: the secret to import is not a valid key");
    }
    return StoreNewKey(key, label);
}

bool CWallet::ExportSecret(const uint160& keyId, ByteVec& secret) const {
    CScopedLock lock(m_walletLock);
    WipeBytes(secret);
    if (IsLocked()) {
        return LogError("purse: a secret cannot be exported while the purse is locked");
    }
    CKey key;
    if (!GetKey(keyId, key)) {
        return LogError("purse: key %s is not in the purse", keyId.GetHex().c_str());
    }
    if (!key.GetSecret(secret)) {
        return LogError("purse: the secret of key %s could not be read",
                        keyId.GetHex().c_str());
    }
    return true;
}

void CWallet::SetFeePerKb(int64 fee) {
    CScopedLock lock(m_walletLock);
    if (fee < 0 || !MoneyRange(fee)) {
        LogError("purse: the fee rate %lld is out of range and was not applied", (long long)fee);
        return;
    }
    m_feePerKb = fee;
    if (m_loaded && !PurseWriteSetting(m_db, PURSE_SETTING_FEE_PER_KB, fee)) {
        LogPrintf("purse: the fee rate applies until restart only, it could not be stored");
    }
}

int64 CWallet::GetFeePerKb() const {
    CScopedLock lock(m_walletLock);
    return m_feePerKb;
}

bool CWallet::IsMine(const CTxOut& out) const {
    uint160 keyId;
    if (!ExtractKeyId(out.m_scriptPubKey, keyId)) {
        return false;
    }
    return HaveKey(keyId);
}

bool CWallet::IsMine(const CTransaction& tx) const {
    for (size_t i = 0; i < tx.m_vout.size(); i++) {
        if (IsMine(tx.m_vout[i])) {
            return true;
        }
    }
    return false;
}

bool CWallet::IsFromMe(const CTransaction& tx) const {
    bool allMine = false;
    return GetDebit(tx, &allMine) > 0;
}

int64 CWallet::GetCredit(const CTransaction& tx) const {
    int64 credit = 0;
    for (size_t i = 0; i < tx.m_vout.size(); i++) {
        const CTxOut& out = tx.m_vout[i];
        if (out.m_value > 0 && MoneyRange(out.m_value) && IsMine(out)) {
            credit += out.m_value;
        }
    }
    return credit;
}

int64 CWallet::GetDebit(const CTransaction& tx, bool* allMine) const {
    CScopedLock lock(m_walletLock);
    int64 debit = 0;
    bool every = !tx.m_vin.empty();
    if (tx.IsCoinBase()) {
        every = false;
    } else {
        for (size_t i = 0; i < tx.m_vin.size(); i++) {
            const COutPoint& prevout = tx.m_vin[i].m_prevout;
            std::map<uint256, CWalletTx>::const_iterator it = m_txs.find(prevout.m_hash);
            if (it == m_txs.end() || prevout.m_n >= it->second.m_tx.m_vout.size()) {
                every = false;
                continue;
            }
            const CTxOut& out = it->second.m_tx.m_vout[prevout.m_n];
            if (!IsMine(out) || out.m_value <= 0 || !MoneyRange(out.m_value)) {
                every = false;
                continue;
            }
            debit += out.m_value;
        }
    }
    if (allMine != NULL) {
        *allMine = every;
    }
    return debit;
}

bool CWallet::PersistTx(const CWalletTx& wtx) {
    if (!m_loaded) {
        return LogError("purse: a transaction cannot be stored before the purse is loaded");
    }
    return PurseWriteTx(m_db, wtx);
}

void CWallet::MarkInputsSpent(const CTransaction& tx) {
    if (tx.IsCoinBase()) {
        return;
    }
    for (size_t i = 0; i < tx.m_vin.size(); i++) {
        const COutPoint& prevout = tx.m_vin[i].m_prevout;
        std::map<uint256, CWalletTx>::iterator it = m_txs.find(prevout.m_hash);
        if (it == m_txs.end() || prevout.m_n >= it->second.m_tx.m_vout.size()) {
            continue;
        }
        if (it->second.IsSpent(prevout.m_n)) {
            continue;
        }
        it->second.MarkSpent(prevout.m_n, true);
        PersistTx(it->second);
    }
}

void CWallet::RecomputeSpent() {
    std::map<uint256, CWalletTx>::iterator it;
    for (it = m_txs.begin(); it != m_txs.end(); ++it) {
        for (unsigned int n = 0; n < it->second.m_tx.m_vout.size(); n++) {
            it->second.MarkSpent(n, false);
        }
    }
    for (it = m_txs.begin(); it != m_txs.end(); ++it) {
        const CTransaction& tx = it->second.m_tx;
        if (tx.IsCoinBase()) {
            continue;
        }
        for (size_t i = 0; i < tx.m_vin.size(); i++) {
            const COutPoint& prevout = tx.m_vin[i].m_prevout;
            std::map<uint256, CWalletTx>::iterator prev = m_txs.find(prevout.m_hash);
            if (prev != m_txs.end()) {
                prev->second.MarkSpent(prevout.m_n, true);
            }
        }
    }
}

bool CWallet::AddToPurse(const CTransaction& tx, int height, int64 time) {
    CScopedLock lock(m_walletLock);
    if (!m_loaded) {
        return LogError("purse: a transaction arrived before the purse is loaded");
    }
    uint256 hash = tx.GetHash();
    std::map<uint256, CWalletTx>::iterator it = m_txs.find(hash);
    if (it == m_txs.end()) {
        CWalletTx wtx(tx, (int32)height, time);
        wtx.m_fromMe = IsFromMe(tx);
        it = m_txs.insert(std::make_pair(hash, wtx)).first;
        LogDebug("purse", "new transaction %s at height %d", hash.GetHex().c_str(), height);
    } else {
        if (it->second.m_height == height) {
            // Nothing new; the inputs are still checked because the
            // outputs they spend may have been learned since.
            MarkInputsSpent(tx);
            return true;
        }
        // The first sighting keeps its time; only the confirmation moves.
        it->second.m_height = (int32)height;
        LogDebug("purse", "transaction %s now at height %d", hash.GetHex().c_str(), height);
    }
    MarkInputsSpent(tx);
    return PersistTx(it->second);
}

int CWallet::ProcessBlockTransactions(const CBlock& block, int height) {
    int found = 0;
    for (size_t i = 0; i < block.m_vtx.size(); i++) {
        const CTransaction& tx = block.m_vtx[i];
        if (!IsMine(tx) && !IsFromMe(tx)) {
            continue;
        }
        if (AddToPurse(tx, height, (int64)block.m_header.m_time)) {
            found++;
        }
    }
    return found;
}

void CWallet::OnTransactionAccepted(const CTransaction& tx) {
    CScopedLock lock(m_walletLock);
    if (!m_loaded) {
        return;
    }
    if (IsMine(tx) || IsFromMe(tx)) {
        AddToPurse(tx, WALLET_TX_UNCONFIRMED, GetTime());
    }
}

void CWallet::OnBlockConnected(const CBlock& block, const CBlockIndex* index) {
    CScopedLock lock(m_walletLock);
    if (!m_loaded || index == NULL) {
        return;
    }
    int found = ProcessBlockTransactions(block, index->m_height);
    if (found > 0) {
        LogDebug("purse", "block at height %d holds %d purse transactions", index->m_height,
                 found);
    }
}

void CWallet::OnBlockDisconnected(const CBlock& block, const CBlockIndex* index) {
    CScopedLock lock(m_walletLock);
    if (!m_loaded) {
        return;
    }
    for (size_t i = 0; i < block.m_vtx.size(); i++) {
        uint256 hash = block.m_vtx[i].GetHash();
        std::map<uint256, CWalletTx>::iterator it = m_txs.find(hash);
        if (it == m_txs.end()) {
            continue;
        }
        if (it->second.IsCoinBase()) {
            // The reward of a block that left the best chain is gone for
            // good; it spent nothing, so no flags have to be undone.
            m_txs.erase(it);
            PurseEraseTx(m_db, hash);
            continue;
        }
        it->second.m_height = WALLET_TX_UNCONFIRMED;
        PersistTx(it->second);
    }
    LogDebug("purse", "block at height %d left the best chain",
             index != NULL ? index->m_height : WALLET_TX_UNCONFIRMED);
}

void CWallet::OnBestChainChanged(const CBlockIndex* tip) {
    if (tip != NULL) {
        LogDebug("purse", "best chain now ends at height %d", tip->m_height);
    }
}

int CWallet::Rescan() {
    CScopedLock chainLock(g_chainLock);
    CScopedLock lock(m_walletLock);
    if (!m_loaded) {
        LogError("purse: a rescan was requested before the purse is loaded");
        return 0;
    }
    int tipHeight = ChainHeight();
    int found = 0;
    LogPrintf("purse: rescanning the ledger up to height %d", tipHeight);
    for (int height = 0; height <= tipHeight; height++) {
        if (ShutdownRequested()) {
            LogPrintf("purse: rescan interrupted at height %d", height);
            break;
        }
        const CBlockIndex* index = ChainAt(height);
        CBlock block;
        if (index == NULL || !ReadBlock(index, block)) {
            LogError("purse: rescan stopped, the block at height %d could not be read", height);
            break;
        }
        found += ProcessBlockTransactions(block, height);
    }
    RecomputeSpent();
    LogPrintf("purse: rescan found %d transactions", found);
    return found;
}

CWallet* GetWallet() {
    CScopedLock lock(g_walletPointerLock);
    return g_wallet;
}

void SetWallet(CWallet* wallet) {
    CScopedLock lock(g_walletPointerLock);
    g_wallet = wallet;
}
// guard chain reorg walk
// clarify script interpreter stack
// optimize key pool refill under load
// refactor bloom filter sizing
