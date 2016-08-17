#include "keystore_crypted.h"

#include "crypto_random.h"
#include "crypto_sha256d.h"
#include "keystore_kdf.h"
#include "util_log.h"

namespace {

// The vector for the secret of a key is taken from the hash of its public
// key, so that equal secrets never give equal ciphertexts and nothing
// besides the ciphertext has to be stored.
ByteVec SecretIv(const CPubKey& pubkey) {
    uint256 hash = Hash256(pubkey.Raw());
    return ByteVec(hash.begin(), hash.begin() + KDF_IV_SIZE);
}

bool PassphraseAcceptable(const std::string& passphrase) {
    return passphrase.size() >= PASSPHRASE_MIN_LENGTH &&
           passphrase.size() <= PASSPHRASE_MAX_LENGTH;
}

bool EncryptSecret(const ByteVec& masterKey, const CKey& key, CPubKey& pubkey,
                   ByteVec& cryptedSecret) {
    pubkey = key.GetPubKey();
    ByteVec secret;
    if (!pubkey.IsValid() || !key.GetSecret(secret)) {
        WipeBytes(secret);
        return LogError("keystore: a key could not be exported for encryption");
    }
    bool ok = AesEncrypt(masterKey, SecretIv(pubkey), secret, cryptedSecret);
    WipeBytes(secret);
    return ok;
}

// Decrypts a stored secret and accepts it only when it reproduces the
// public key it is stored under.
bool DecryptSecret(const ByteVec& masterKey, const CPubKey& pubkey,
                   const ByteVec& cryptedSecret, CKey& key) {
    ByteVec secret;
    if (!AesDecrypt(masterKey, SecretIv(pubkey), cryptedSecret, secret)) {
        return false;
    }
    bool ok = secret.size() == SECRET_SIZE && key.SetSecret(secret);
    WipeBytes(secret);
    if (!ok || key.GetPubKey() != pubkey) {
        key.Clear();
        return false;
    }
    return true;
}

// Encrypts the master key under a key derived from the passphrase and a
// fresh salt.
bool WrapMasterKey(const std::string& passphrase, const ByteVec& masterKey, uint32 iterations,
                   CMasterKey& master) {
    ByteVec salt(MASTER_SALT_SIZE);
    if (!RandomBytes(&salt[0], salt.size())) {
        return LogError("keystore: no random bytes for the salt of the master key");
    }
    ByteVec key;
    ByteVec iv;
    ByteVec crypted;
    bool ok = DeriveKey(passphrase, salt, iterations, key, iv) &&
              AesEncrypt(key, iv, masterKey, crypted);
    WipeBytes(key);
    WipeBytes(iv);
    if (!ok) {
        return LogError("keystore: the master key could not be encrypted");
    }
    master.m_cryptedKey = crypted;
    master.m_salt = salt;
    master.m_iterations = iterations;
    return true;
}

bool UnwrapMasterKey(const std::string& passphrase, const CMasterKey& master,
                     ByteVec& masterKey) {
    WipeBytes(masterKey);
    if (master.IsNull()) {
        return LogError("keystore: the master key record is empty");
    }
    ByteVec key;
    ByteVec iv;
    bool ok = DeriveKey(passphrase, master.m_salt, master.m_iterations, key, iv) &&
              AesDecrypt(key, iv, master.m_cryptedKey, masterKey);
    WipeBytes(key);
    WipeBytes(iv);
    if (!ok || masterKey.size() != MASTER_KEY_SIZE) {
        WipeBytes(masterKey);
        return false;
    }
    return true;
}

}

CMasterKey::CMasterKey() {
    SetNull();
}

void CMasterKey::SetNull() {
    m_cryptedKey.clear();
    m_salt.clear();
    m_iterations = 0;
}

bool CMasterKey::IsNull() const {
    return m_cryptedKey.empty();
}

CCryptedKeyStore::CCryptedKeyStore() : m_crypted(false) {
}

CCryptedKeyStore::~CCryptedKeyStore() {
    WipeBytes(m_masterKey);
}

bool CCryptedKeyStore::IsCrypted() const {
    CScopedLock lock(m_keyLock);
    return m_crypted;
}

bool CCryptedKeyStore::IsLocked() const {
    CScopedLock lock(m_keyLock);
    return m_crypted && m_masterKey.empty();
}

bool CCryptedKeyStore::SetupEncryption(const std::string& passphrase, CMasterKey& master) {
    CScopedLock lock(m_keyLock);
    if (m_crypted) {
        return LogError("keystore: the keys are already encrypted");
    }
    if (!PassphraseAcceptable(passphrase)) {
        return LogError("keystore: a passphrase must have between %u and %u characters",
                        (unsigned int)PASSPHRASE_MIN_LENGTH, (unsigned int)PASSPHRASE_MAX_LENGTH);
    }

    ByteVec masterKey(MASTER_KEY_SIZE);
    if (!RandomBytes(&masterKey[0], masterKey.size())) {
        WipeBytes(masterKey);
        return LogError("keystore: no random bytes for the master key");
    }
    CMasterKey record;
    if (!WrapMasterKey(passphrase, masterKey, MASTER_DEFAULT_ITERATIONS, record)) {
        WipeBytes(masterKey);
        return false;
    }

    // Encrypt everything first; the store changes only when every key
    // made it, so a failure leaves it exactly as it was.
    std::map<uint160, std::pair<CPubKey, ByteVec> > crypted;
    for (std::map<uint160, CKey>::const_iterator it = m_keys.begin(); it != m_keys.end(); ++it) {
        CPubKey pubkey;
        ByteVec cryptedSecret;
        if (!EncryptSecret(masterKey, it->second, pubkey, cryptedSecret)) {
            WipeBytes(masterKey);
            return LogError("keystore: key %s could not be encrypted",
                            it->first.GetHex().c_str());
        }
        crypted[it->first] = std::make_pair(pubkey, cryptedSecret);
    }

    m_cryptedKeys.swap(crypted);
    ClearPlainKeys();
    m_masterKey.swap(masterKey);
    m_crypted = true;
    master = record;
    return true;
}

bool CCryptedKeyStore::Unlock(const std::string& passphrase, const CMasterKey& master) {
    CScopedLock lock(m_keyLock);
    if (!m_crypted) {
        return LogError("keystore: the keys are not encrypted, there is nothing to unlock");
    }
    if (!PassphraseAcceptable(passphrase)) {
        return LogError("keystore: a passphrase must have between %u and %u characters",
                        (unsigned int)PASSPHRASE_MIN_LENGTH, (unsigned int)PASSPHRASE_MAX_LENGTH);
    }
    ByteVec masterKey;
    if (!UnwrapMasterKey(passphrase, master, masterKey)) {
        LogPrintf("keystore: unlock refused, the passphrase does not open the master key");
        return false;
    }
    // The padding check lets a wrong passphrase through once in a few
    // hundred tries; one stored key settles it.
    if (!m_cryptedKeys.empty()) {
        std::map<uint160, std::pair<CPubKey, ByteVec> >::const_iterator it = m_cryptedKeys.begin();
        CKey probe;
        if (!DecryptSecret(masterKey, it->second.first, it->second.second, probe)) {
            WipeBytes(masterKey);
            LogPrintf("keystore: unlock refused, the master key does not open the stored keys");
            return false;
        }
    }
    WipeBytes(m_masterKey);
    m_masterKey.swap(masterKey);
    return true;
}

void CCryptedKeyStore::Lock() {
    CScopedLock lock(m_keyLock);
    WipeBytes(m_masterKey);
}

bool CCryptedKeyStore::ChangePassphrase(const std::string& oldPassphrase,
                                        const std::string& newPassphrase, CMasterKey& master) {
    CScopedLock lock(m_keyLock);
    if (!m_crypted) {
        return LogError("keystore: the keys are not encrypted, there is no passphrase to change");
    }
    if (!PassphraseAcceptable(oldPassphrase) || !PassphraseAcceptable(newPassphrase)) {
        return LogError("keystore: a passphrase must have between %u and %u characters",
                        (unsigned int)PASSPHRASE_MIN_LENGTH, (unsigned int)PASSPHRASE_MAX_LENGTH);
    }
    ByteVec masterKey;
    if (!UnwrapMasterKey(oldPassphrase, master, masterKey)) {
        LogPrintf("keystore: passphrase change refused, the old passphrase is wrong");
        return false;
    }
    if (!m_cryptedKeys.empty()) {
        std::map<uint160, std::pair<CPubKey, ByteVec> >::const_iterator it = m_cryptedKeys.begin();
        CKey probe;
        if (!DecryptSecret(masterKey, it->second.first, it->second.second, probe)) {
            WipeBytes(masterKey);
            LogPrintf("keystore: passphrase change refused, the old passphrase is wrong");
            return false;
        }
    }
    uint32 iterations = master.m_iterations;
    if (iterations == 0) {
        iterations = MASTER_DEFAULT_ITERATIONS;
    }
    CMasterKey record;
    bool ok = WrapMasterKey(newPassphrase, masterKey, iterations, record);
    WipeBytes(masterKey);
    if (!ok) {
        return false;
    }
    master = record;
    return true;
}

bool CCryptedKeyStore::AddCryptedKey(const CPubKey& pubkey, const ByteVec& cryptedSecret) {
    CScopedLock lock(m_keyLock);
    if (!pubkey.IsValid()) {
        return LogError("keystore: an encrypted key with a malformed public key was refused");
    }
    // A 32-byte secret always encrypts to exactly three blocks.
    if (cryptedSecret.size() != SECRET_SIZE + AES_BLOCK_BYTES) {
        return LogError("keystore: an encrypted secret of %u bytes was refused",
                        (unsigned int)cryptedSecret.size());
    }
    if (!m_keys.empty()) {
        return LogError("keystore: clear and encrypted keys cannot be kept together");
    }
    m_cryptedKeys[pubkey.GetId()] = std::make_pair(pubkey, cryptedSecret);
    m_crypted = true;
    return true;
}

void CCryptedKeyStore::GetCryptedKeys(std::vector<std::pair<CPubKey, ByteVec> >& out) const {
    CScopedLock lock(m_keyLock);
    out.clear();
    std::map<uint160, std::pair<CPubKey, ByteVec> >::const_iterator it;
    for (it = m_cryptedKeys.begin(); it != m_cryptedKeys.end(); ++it) {
        out.push_back(it->second);
    }
}

bool CCryptedKeyStore::AddKey(const CKey& key) {
    CScopedLock lock(m_keyLock);
    if (!m_crypted) {
        return CBasicKeyStore::AddKey(key);
    }
    if (m_masterKey.empty()) {
        return LogError("keystore: a key cannot be added while the keys are locked");
    }
    if (!key.IsValid()) {
        return LogError("keystore: the key to add holds no valid secret");
    }
    CPubKey pubkey;
    ByteVec cryptedSecret;
    if (!EncryptSecret(m_masterKey, key, pubkey, cryptedSecret)) {
        return false;
    }
    m_cryptedKeys[pubkey.GetId()] = std::make_pair(pubkey, cryptedSecret);
    return true;
}

bool CCryptedKeyStore::HaveKey(const uint160& id) const {
    CScopedLock lock(m_keyLock);
    if (!m_crypted) {
        return CBasicKeyStore::HaveKey(id);
    }
    return m_cryptedKeys.find(id) != m_cryptedKeys.end();
}

bool CCryptedKeyStore::GetKey(const uint160& id, CKey& key) const {
    CScopedLock lock(m_keyLock);
    if (!m_crypted) {
        return CBasicKeyStore::GetKey(id, key);
    }
    if (m_masterKey.empty()) {
        LogDebug("keystore", "key %s requested while the keys are locked", id.GetHex().c_str());
        return false;
    }
    std::map<uint160, std::pair<CPubKey, ByteVec> >::const_iterator it = m_cryptedKeys.find(id);
    if (it == m_cryptedKeys.end()) {
        LogDebug("keystore", "no key with identifier %s", id.GetHex().c_str());
        return false;
    }
    if (!DecryptSecret(m_masterKey, it->second.first, it->second.second, key)) {
        return LogError("keystore: the stored secret of key %s does not decrypt",
                        id.GetHex().c_str());
    }
    return true;
}

bool CCryptedKeyStore::GetPubKey(const uint160& id, CPubKey& pubkey) const {
    CScopedLock lock(m_keyLock);
    if (!m_crypted) {
        return CBasicKeyStore::GetPubKey(id, pubkey);
    }
    std::map<uint160, std::pair<CPubKey, ByteVec> >::const_iterator it = m_cryptedKeys.find(id);
    if (it == m_cryptedKeys.end()) {
        LogDebug("keystore", "no public key with identifier %s", id.GetHex().c_str());
        return false;
    }
    pubkey = it->second.first;
    return true;
}

void CCryptedKeyStore::GetKeyIds(std::vector<uint160>& ids) const {
    CScopedLock lock(m_keyLock);
    if (!m_crypted) {
        CBasicKeyStore::GetKeyIds(ids);
        return;
    }
    ids.clear();
    std::map<uint160, std::pair<CPubKey, ByteVec> >::const_iterator it;
    for (it = m_cryptedKeys.begin(); it != m_cryptedKeys.end(); ++it) {
        ids.push_back(it->first);
    }
}

bool CCryptedKeyStore::GetCryptedSecret(const uint160& id, ByteVec& cryptedSecret) const {
    CScopedLock lock(m_keyLock);
    cryptedSecret.clear();
    std::map<uint160, std::pair<CPubKey, ByteVec> >::const_iterator it = m_cryptedKeys.find(id);
    if (it == m_cryptedKeys.end()) {
        LogDebug("keystore", "no encrypted secret with identifier %s", id.GetHex().c_str());
        return false;
    }
    cryptedSecret = it->second.second;
    return true;
}
// reorder signal handlers
