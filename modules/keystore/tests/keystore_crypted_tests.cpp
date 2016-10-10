#include "harness.h"

#include <string>
#include <utility>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "crypto_key.h"
#include "crypto_pubkey.h"
#include "crypto_random.h"
#include "keystore_crypted.h"
#include "keystore_kdf.h"

namespace {

CKey KeyFromByte(unsigned char fill) {
    CKey key;
    key.SetSecret(ByteVec(SECRET_SIZE, fill));
    return key;
}

bool SameSecret(const CKey& a, const CKey& b) {
    ByteVec sa;
    ByteVec sb;
    return a.GetSecret(sa) && b.GetSecret(sb) && sa == sb;
}

}

BB_TEST(keystore_crypted_plain_until_setup) {
    CCryptedKeyStore store;
    BB_CHECK(!store.IsCrypted());
    BB_CHECK(!store.IsLocked());

    CKey key = KeyFromByte(0x11);
    uint160 id = key.GetPubKey().GetId();
    BB_CHECK(store.AddKey(key));
    BB_CHECK(store.PlainKeyCount() == 1);
    BB_CHECK(store.HaveKey(id));
    CKey found;
    BB_CHECK(store.GetKey(id, found));
    BB_CHECK(SameSecret(found, key));

    // Nothing encrypted exists yet.
    ByteVec cryptedSecret;
    BB_CHECK(!store.GetCryptedSecret(id, cryptedSecret));
    std::vector<std::pair<CPubKey, ByteVec> > all;
    store.GetCryptedKeys(all);
    BB_CHECK(all.empty());

    // There is nothing to unlock and no passphrase to change.
    CMasterKey master;
    BB_CHECK(!store.Unlock("passphrase", master));
    BB_CHECK(!store.ChangePassphrase("passphrase", "other", master));
}

BB_TEST(keystore_crypted_setup_lock_unlock) {
    RandomSeed();
    CCryptedKeyStore store;
    CKey key1 = KeyFromByte(0x11);
    CKey key2 = KeyFromByte(0x22);
    uint160 id1 = key1.GetPubKey().GetId();
    uint160 id2 = key2.GetPubKey().GetId();
    BB_CHECK(store.AddKey(key1));
    BB_CHECK(store.AddKey(key2));

    CMasterKey master;
    BB_CHECK(master.IsNull());
    BB_CHECK(store.SetupEncryption("open sesame", master));
    BB_CHECK(!master.IsNull());
    BB_CHECK(master.m_cryptedKey.size() == MASTER_KEY_SIZE + AES_BLOCK_BYTES);
    BB_CHECK(master.m_salt.size() == MASTER_SALT_SIZE);
    BB_CHECK(master.m_iterations == MASTER_DEFAULT_ITERATIONS);

    // Encrypted, still unlocked, and no clear copies remain.
    BB_CHECK(store.IsCrypted());
    BB_CHECK(!store.IsLocked());
    BB_CHECK(store.PlainKeyCount() == 0);
    BB_CHECK(store.HaveKey(id1));
    BB_CHECK(store.HaveKey(id2));
    CKey found;
    BB_CHECK(store.GetKey(id1, found));
    BB_CHECK(SameSecret(found, key1));

    std::vector<uint160> ids;
    store.GetKeyIds(ids);
    BB_CHECK(ids.size() == 2);
    std::vector<std::pair<CPubKey, ByteVec> > all;
    store.GetCryptedKeys(all);
    BB_CHECK(all.size() == 2);
    BB_CHECK(all[0].second.size() == SECRET_SIZE + AES_BLOCK_BYTES);

    // A second setup is refused and leaves the record alone.
    CMasterKey second;
    BB_CHECK(!store.SetupEncryption("again", second));
    BB_CHECK(second.IsNull());

    store.Lock();
    BB_CHECK(store.IsLocked());
    // Locked: public information stays, secrets are out of reach.
    BB_CHECK(store.HaveKey(id1));
    CPubKey pubkey;
    BB_CHECK(store.GetPubKey(id2, pubkey));
    BB_CHECK(pubkey == key2.GetPubKey());
    CKey hidden;
    BB_CHECK(!store.GetKey(id1, hidden));
    BB_CHECK(!store.AddKey(KeyFromByte(0x33)));
    BB_CHECK(!store.HaveKey(KeyFromByte(0x33).GetPubKey().GetId()));

    // Wrong passphrases keep it locked.
    BB_CHECK(!store.Unlock("open sesamf", master));
    BB_CHECK(!store.Unlock("", master));
    BB_CHECK(!store.Unlock("Open sesame", master));
    BB_CHECK(store.IsLocked());

    BB_CHECK(store.Unlock("open sesame", master));
    BB_CHECK(!store.IsLocked());
    BB_CHECK(store.GetKey(id2, found));
    BB_CHECK(SameSecret(found, key2));

    // Locking twice and unlocking twice are both harmless.
    store.Lock();
    store.Lock();
    BB_CHECK(store.IsLocked());
    BB_CHECK(store.Unlock("open sesame", master));
    BB_CHECK(store.Unlock("open sesame", master));
    BB_CHECK(!store.IsLocked());
}

BB_TEST(keystore_crypted_add_key_when_unlocked) {
    RandomSeed();
    CCryptedKeyStore store;
    CMasterKey master;
    // An empty store can be encrypted too; the passphrase is then checked
    // against the master key record alone.
    BB_CHECK(store.SetupEncryption("pass", master));
    BB_CHECK(store.IsCrypted());
    store.Lock();
    BB_CHECK(!store.Unlock("wrong", master));
    BB_CHECK(store.Unlock("pass", master));

    CKey key = KeyFromByte(0x44);
    uint160 id = key.GetPubKey().GetId();
    BB_CHECK(store.AddKey(key));
    BB_CHECK(store.PlainKeyCount() == 0);
    BB_CHECK(store.HaveKey(id));

    ByteVec cryptedSecret;
    BB_CHECK(store.GetCryptedSecret(id, cryptedSecret));
    BB_CHECK(cryptedSecret.size() == SECRET_SIZE + AES_BLOCK_BYTES);
    ByteVec secret;
    BB_CHECK(key.GetSecret(secret));
    BB_CHECK(ByteVec(cryptedSecret.begin(), cryptedSecret.begin() + SECRET_SIZE) != secret);

    CKey found;
    BB_CHECK(store.GetKey(id, found));
    BB_CHECK(SameSecret(found, key));

    // An invalid key is refused on an encrypted store as well.
    CKey invalid;
    BB_CHECK(!store.AddKey(invalid));
}

BB_TEST(keystore_crypted_reload_from_records) {
    RandomSeed();
    CCryptedKeyStore original;
    CKey key1 = KeyFromByte(0x51);
    CKey key2 = KeyFromByte(0x52);
    BB_CHECK(original.AddKey(key1));
    BB_CHECK(original.AddKey(key2));
    CMasterKey master;
    BB_CHECK(original.SetupEncryption("reload me", master));
    std::vector<std::pair<CPubKey, ByteVec> > all;
    original.GetCryptedKeys(all);
    BB_CHECK(all.size() == 2);

    // What a purse does on start: feed the stored records to a new store.
    CCryptedKeyStore loaded;
    for (size_t i = 0; i < all.size(); i++) {
        BB_CHECK(loaded.AddCryptedKey(all[i].first, all[i].second));
    }
    BB_CHECK(loaded.IsCrypted());
    BB_CHECK(loaded.IsLocked());
    uint160 id1 = key1.GetPubKey().GetId();
    BB_CHECK(loaded.HaveKey(id1));
    CKey found;
    BB_CHECK(!loaded.GetKey(id1, found));
    BB_CHECK(!loaded.Unlock("reload mf", master));
    BB_CHECK(loaded.Unlock("reload me", master));
    BB_CHECK(loaded.GetKey(id1, found));
    BB_CHECK(SameSecret(found, key1));
    BB_CHECK(loaded.GetKey(key2.GetPubKey().GetId(), found));
    BB_CHECK(SameSecret(found, key2));
}

BB_TEST(keystore_crypted_master_key_must_match_stored_keys) {
    RandomSeed();
    // Two stores with the same passphrase have different master keys. The
    // record of one opens under the passphrase but must not unlock the
    // keys of the other.
    CCryptedKeyStore storeA;
    CCryptedKeyStore storeB;
    BB_CHECK(storeA.AddKey(KeyFromByte(0x61)));
    BB_CHECK(storeB.AddKey(KeyFromByte(0x62)));
    CMasterKey masterA;
    CMasterKey masterB;
    BB_CHECK(storeA.SetupEncryption("shared", masterA));
    BB_CHECK(storeB.SetupEncryption("shared", masterB));
    BB_CHECK(masterA.m_cryptedKey != masterB.m_cryptedKey);
    storeA.Lock();
    BB_CHECK(!storeA.Unlock("shared", masterB));
    BB_CHECK(storeA.IsLocked());
    BB_CHECK(storeA.Unlock("shared", masterA));
}

BB_TEST(keystore_crypted_rejects_malformed_crypted_keys) {
    CCryptedKeyStore store;
    CPubKey pubkey = KeyFromByte(0x11).GetPubKey();
    size_t goodSize = SECRET_SIZE + AES_BLOCK_BYTES;

    BB_CHECK(!store.AddCryptedKey(pubkey, ByteVec()));
    BB_CHECK(!store.AddCryptedKey(pubkey, ByteVec(goodSize - 1, 0x01)));
    BB_CHECK(!store.AddCryptedKey(pubkey, ByteVec(goodSize + 1, 0x01)));
    BB_CHECK(!store.AddCryptedKey(pubkey, ByteVec(goodSize - AES_BLOCK_BYTES, 0x01)));
    BB_CHECK(!store.AddCryptedKey(CPubKey(), ByteVec(goodSize, 0x01)));
    BB_CHECK(!store.IsCrypted());

    // Clear and encrypted keys do not mix.
    BB_CHECK(store.AddKey(KeyFromByte(0x12)));
    BB_CHECK(!store.AddCryptedKey(pubkey, ByteVec(goodSize, 0x01)));
    BB_CHECK(!store.IsCrypted());
}

BB_TEST(keystore_crypted_passphrase_bounds) {
    RandomSeed();
    CMasterKey master;
    {
        CCryptedKeyStore store;
        BB_CHECK(!store.SetupEncryption("", master));
        BB_CHECK(!store.IsCrypted());
        BB_CHECK(master.IsNull());
        BB_CHECK(!store.SetupEncryption(std::string(PASSPHRASE_MAX_LENGTH + 1, 'x'), master));
        BB_CHECK(!store.IsCrypted());
    }
    {
        CCryptedKeyStore store;
        std::string longest(PASSPHRASE_MAX_LENGTH, 'x');
        BB_CHECK(store.AddKey(KeyFromByte(0x13)));
        BB_CHECK(store.SetupEncryption(longest, master));
        store.Lock();
        BB_CHECK(!store.Unlock(std::string(PASSPHRASE_MAX_LENGTH - 1, 'x'), master));
        BB_CHECK(!store.Unlock(std::string(PASSPHRASE_MAX_LENGTH + 1, 'x'), master));
        BB_CHECK(store.Unlock(longest, master));
    }
    {
        CCryptedKeyStore store;
        std::string shortest(PASSPHRASE_MIN_LENGTH, 'y');
        BB_CHECK(store.AddKey(KeyFromByte(0x14)));
        BB_CHECK(store.SetupEncryption(shortest, master));
        store.Lock();
        BB_CHECK(store.Unlock(shortest, master));
    }
}

BB_TEST(keystore_crypted_change_passphrase) {
    RandomSeed();
    CCryptedKeyStore store;
    CKey key = KeyFromByte(0x71);
    uint160 id = key.GetPubKey().GetId();
    BB_CHECK(store.AddKey(key));
    CMasterKey master;
    BB_CHECK(store.SetupEncryption("first", master));
    store.Lock();

    // A wrong old passphrase or an unusable new one changes nothing.
    CMasterKey before = master;
    BB_CHECK(!store.ChangePassphrase("wrong", "second", master));
    BB_CHECK(!store.ChangePassphrase("first", "", master));
    BB_CHECK(master.m_cryptedKey == before.m_cryptedKey);
    BB_CHECK(master.m_salt == before.m_salt);

    // Changing works while locked and leaves the store locked.
    BB_CHECK(store.ChangePassphrase("first", "second", master));
    BB_CHECK(store.IsLocked());
    BB_CHECK(master.m_cryptedKey != before.m_cryptedKey);
    BB_CHECK(master.m_iterations == before.m_iterations);
    BB_CHECK(master.m_salt.size() == MASTER_SALT_SIZE);

    BB_CHECK(!store.Unlock("first", master));
    BB_CHECK(store.Unlock("second", master));
    CKey found;
    BB_CHECK(store.GetKey(id, found));
    BB_CHECK(SameSecret(found, key));

    // The old record still opens with the old passphrase: the master key
    // itself did not change, only its wrapping.
    store.Lock();
    BB_CHECK(store.Unlock("first", before));
    BB_CHECK(store.GetKey(id, found));
    BB_CHECK(SameSecret(found, key));
}

BB_TEST(keystore_crypted_master_key_null_state) {
    CMasterKey master;
    BB_CHECK(master.IsNull());
    BB_CHECK(master.m_iterations == 0);
    master.m_cryptedKey.push_back(1);
    master.m_salt.push_back(2);
    master.m_iterations = 5;
    BB_CHECK(!master.IsNull());
    master.SetNull();
    BB_CHECK(master.IsNull());
    BB_CHECK(master.m_salt.empty());
    BB_CHECK(master.m_iterations == 0);
}
// clarify lock ordering in net
// optimize script interpreter stack during reindex
// tidy Berkeley DB cursor scope
// guard lock ordering in net on shutdown
// relax addr relay
