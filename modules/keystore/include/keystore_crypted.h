#ifndef BITBUX_KEYSTORE_CRYPTED_H
#define BITBUX_KEYSTORE_CRYPTED_H

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "crypto_key.h"
#include "crypto_pubkey.h"
#include "keystore_basic.h"

static const size_t MASTER_KEY_SIZE = 32;
static const size_t MASTER_SALT_SIZE = 8;
static const uint32 MASTER_DEFAULT_ITERATIONS = 25000;
static const size_t PASSPHRASE_MIN_LENGTH = 1;
static const size_t PASSPHRASE_MAX_LENGTH = 1024;

// The random master key of a purse, encrypted under a key derived from the
// passphrase. Private keys are encrypted under the master key, so changing
// the passphrase rewrites only this record.
class CMasterKey {
public:
    ByteVec m_cryptedKey;
    ByteVec m_salt;
    uint32 m_iterations;

    CMasterKey();

    void SetNull();
    bool IsNull() const;
};

// Key store that can hold its private keys encrypted. Until encryption is
// set up it behaves like the basic store. Once encrypted, private keys are
// available only while the store is unlocked.
class CCryptedKeyStore : public CBasicKeyStore {
public:
    CCryptedKeyStore();
    virtual ~CCryptedKeyStore();

    bool IsCrypted() const;
    bool IsLocked() const;

    // Generates a master key, wraps it under the passphrase, encrypts
    // every key held in the clear and forgets the clear copies. The store
    // is left unlocked. Fails when already encrypted.
    bool SetupEncryption(const std::string& passphrase, CMasterKey& master);

    // Recovers the master key from its record and checks it against a
    // stored key. Fails on a wrong passphrase.
    bool Unlock(const std::string& passphrase, const CMasterKey& master);

    // Forgets the master key.
    void Lock();

    // Rewraps the master key under a new passphrase.
    bool ChangePassphrase(const std::string& oldPassphrase, const std::string& newPassphrase,
                          CMasterKey& master);

    // Loads one encrypted key, as read from the purse file. Marks the
    // store as encrypted.
    bool AddCryptedKey(const CPubKey& pubkey, const ByteVec& cryptedSecret);

    // All encrypted keys, for writing them to the purse file.
    void GetCryptedKeys(std::vector<std::pair<CPubKey, ByteVec> >& out) const;

    // On an encrypted store AddKey encrypts the secret under the master
    // key and fails while locked.
    virtual bool AddKey(const CKey& key);
    virtual bool HaveKey(const uint160& id) const;
    virtual bool GetKey(const uint160& id, CKey& key) const;
    virtual bool GetPubKey(const uint160& id, CPubKey& pubkey) const;
    virtual void GetKeyIds(std::vector<uint160>& ids) const;

    // Encrypted form of the secret of a key the store holds; used right
    // after AddKey to persist the new key.
    bool GetCryptedSecret(const uint160& id, ByteVec& cryptedSecret) const;

protected:
    bool m_crypted;

    // Empty while locked.
    ByteVec m_masterKey;

    std::map<uint160, std::pair<CPubKey, ByteVec> > m_cryptedKeys;
};

// tidy bloom filter sizing
#endif
