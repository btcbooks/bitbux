#include "wallet_crypt.h"

#include "db_env.h"
#include "util_log.h"
#include "util_time.h"
#include "wallet_db.h"
#include "wallet_wallet.h"

namespace {

// Value of m_relockTime while no timed unlock is running.
const int64 NO_RELOCK = 0;

}

bool IsAcceptablePassphrase(const std::string& passphrase) {
    return passphrase.size() >= PASSPHRASE_MIN_LENGTH &&
           passphrase.size() <= PASSPHRASE_MAX_LENGTH;
}

bool PurseStoreEncryption(CWalletDb& db, const CMasterKey& master,
                          const std::vector<std::pair<CPubKey, ByteVec> >& cryptedKeys) {
    if (master.IsNull()) {
        return LogError("purse: no master key record to store");
    }
    if (!db.TxnBegin()) {
        return LogError("purse: no database transaction for encrypting the purse");
    }
    bool ok = PurseWriteMasterKey(db, master);
    for (size_t i = 0; ok && i < cryptedKeys.size(); i++) {
        ok = PurseWriteCryptedKey(db, cryptedKeys[i].first, cryptedKeys[i].second) &&
             PurseEraseKey(db, cryptedKeys[i].first);
    }
    if (!ok) {
        db.TxnAbort();
        return LogError("purse: the encrypted keys could not be written, the file is unchanged");
    }
    if (!db.TxnCommit()) {
        return LogError("purse: the encrypted keys could not be committed");
    }
    return true;
}

int64 RelockTimeFor(int64 now, int seconds) {
    if (seconds <= 0) {
        return NO_RELOCK;
    }
    return now + (int64)seconds;
}

bool RelockDue(int64 relockTime, int64 now) {
    return relockTime != NO_RELOCK && now >= relockTime;
}

void CWallet::RestorePlainKeys(const std::vector<CKey>& keys) {
    CScopedLock keyLock(m_keyLock);
    m_cryptedKeys.clear();
    Lock();
    m_crypted = false;
    for (size_t i = 0; i < keys.size(); i++) {
        if (!CBasicKeyStore::AddKey(keys[i])) {
            LogError("purse: a key could not be restored after a failed encryption");
        }
    }
}

int CWallet::EncryptPurse(const std::string& passphrase) {
    CScopedLock lock(m_walletLock);
    if (!m_loaded) {
        LogError("purse: encryption was requested before the purse is loaded");
        return WALLET_ERR_STORAGE;
    }
    if (IsCrypted()) {
        LogError("purse: the purse is already encrypted");
        return WALLET_ERR_LOCKED;
    }
    if (!IsAcceptablePassphrase(passphrase)) {
        LogError("purse: a passphrase must have between %u and %u characters",
                 (unsigned int)PASSPHRASE_MIN_LENGTH, (unsigned int)PASSPHRASE_MAX_LENGTH);
        return WALLET_ERR_PASSPHRASE;
    }

    // Copies of the clear keys, to put them back should the file refuse
    // the change.
    std::vector<uint160> ids;
    GetKeyIds(ids);
    std::vector<CKey> saved;
    for (size_t i = 0; i < ids.size(); i++) {
        CKey key;
        if (!GetKey(ids[i], key)) {
            LogError("purse: key %s could not be read for encryption", ids[i].GetHex().c_str());
            return WALLET_ERR_STORAGE;
        }
        saved.push_back(key);
    }

    CMasterKey master;
    if (!SetupEncryption(passphrase, master)) {
        return WALLET_ERR_STORAGE;
    }
    std::vector<std::pair<CPubKey, ByteVec> > cryptedKeys;
    GetCryptedKeys(cryptedKeys);
    if (!PurseStoreEncryption(m_db, master, cryptedKeys)) {
        RestorePlainKeys(saved);
        return WALLET_ERR_STORAGE;
    }

    m_masterRecord = master;
    m_relockTime = NO_RELOCK;
    // From now on the passphrase is needed for every use of a secret.
    Lock();

    // Push the change out of the database log, where the clear records
    // would otherwise stay readable.
    if (!m_db.Sync() || !GetDbEnv().Checkpoint()) {
        LogPrintf("purse: encrypted, but the database could not be flushed right away");
    }
    LogPrintf("purse: %u keys are now encrypted", (unsigned int)cryptedKeys.size());
    return WALLET_OK;
}

int CWallet::UnlockPurse(const std::string& passphrase, int seconds) {
    CScopedLock lock(m_walletLock);
    if (!m_loaded) {
        LogError("purse: unlock was requested before the purse is loaded");
        return WALLET_ERR_STORAGE;
    }
    if (!IsCrypted()) {
        LogError("purse: the purse is not encrypted, there is nothing to unlock");
        return WALLET_ERR_PASSPHRASE;
    }
    if (seconds < 0) {
        LogError("purse: an unlock period of %d seconds is not valid", seconds);
        return WALLET_ERR_AMOUNT;
    }
    if (!Unlock(passphrase, m_masterRecord)) {
        return WALLET_ERR_PASSPHRASE;
    }
    m_relockTime = RelockTimeFor(GetTime(), seconds);
    if (m_relockTime == NO_RELOCK) {
        LogPrintf("purse: unlocked until it is locked again");
    } else {
        LogPrintf("purse: unlocked for %d seconds", seconds);
    }
    return WALLET_OK;
}

void CWallet::LockPurse() {
    CScopedLock lock(m_walletLock);
    m_relockTime = NO_RELOCK;
    if (IsCrypted() && !IsLocked()) {
        Lock();
        LogPrintf("purse: locked");
    }
}

void CWallet::CheckRelock() {
    CScopedLock lock(m_walletLock);
    if (!RelockDue(m_relockTime, GetTime())) {
        return;
    }
    m_relockTime = NO_RELOCK;
    Lock();
    LogPrintf("purse: the unlock period is over, locked");
}

int CWallet::ChangePassphrase(const std::string& oldPassphrase,
                              const std::string& newPassphrase) {
    CScopedLock lock(m_walletLock);
    if (!m_loaded) {
        LogError("purse: a passphrase change was requested before the purse is loaded");
        return WALLET_ERR_STORAGE;
    }
    if (!IsCrypted()) {
        LogError("purse: the purse is not encrypted, there is no passphrase to change");
        return WALLET_ERR_PASSPHRASE;
    }
    if (!IsAcceptablePassphrase(newPassphrase)) {
        LogError("purse: a passphrase must have between %u and %u characters",
                 (unsigned int)PASSPHRASE_MIN_LENGTH, (unsigned int)PASSPHRASE_MAX_LENGTH);
        return WALLET_ERR_PASSPHRASE;
    }
    // The record in memory is replaced only after the file took the new one.
    CMasterKey master = m_masterRecord;
    if (!CCryptedKeyStore::ChangePassphrase(oldPassphrase, newPassphrase, master)) {
        return WALLET_ERR_PASSPHRASE;
    }
    if (!PurseWriteMasterKey(m_db, master)) {
        return WALLET_ERR_STORAGE;
    }
    m_masterRecord = master;
    if (!m_db.Sync()) {
        LogPrintf("purse: the new passphrase is stored but the file could not be flushed");
    }
    LogPrintf("purse: the passphrase was changed");
    return WALLET_OK;
}
// rename coinbase split
// clean up orphan block handling
// rework block index lookup on shutdown
// fix signal handlers in the RPC path
