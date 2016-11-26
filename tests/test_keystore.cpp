#include "harness.h"

#include <string>
#include <vector>

#include "crypto_key.h"
#include "keystore_basic.h"
#include "keystore_crypted.h"

BB_TEST(top_keystore_basic_add_and_get) {
    CBasicKeyStore store;
    CKey key;
    BB_CHECK(key.MakeNewKey());
    uint160 id = key.GetPubKey().GetId();
    BB_CHECK(!store.HaveKey(id));
    BB_CHECK(store.AddKey(key));
    BB_CHECK(store.HaveKey(id));
    CKey loaded;
    BB_CHECK(store.GetKey(id, loaded));
    BB_CHECK(loaded.GetPubKey() == key.GetPubKey());
    std::vector<uint160> ids;
    store.GetKeyIds(ids);
    BB_CHECK(ids.size() == 1);
}

BB_TEST(top_keystore_encrypt_lock_unlock) {
    CCryptedKeyStore store;
    CKey key;
    BB_CHECK(key.MakeNewKey());
    uint160 id = key.GetPubKey().GetId();
    BB_CHECK(store.AddKey(key));
    BB_CHECK(!store.IsCrypted());

    CMasterKey master;
    BB_CHECK(store.SetupEncryption("correct horse", master));
    BB_CHECK(store.IsCrypted());
    BB_CHECK(!master.IsNull());
    BB_CHECK(store.PlainKeyCount() == 0);

    store.Lock();
    BB_CHECK(store.IsLocked());
    CKey loaded;
    BB_CHECK(store.HaveKey(id));
    BB_CHECK(!store.GetKey(id, loaded));

    BB_CHECK(!store.Unlock("wrong horse", master));
    BB_CHECK(store.IsLocked());
    BB_CHECK(store.Unlock("correct horse", master));
    BB_CHECK(store.GetKey(id, loaded));
    BB_CHECK(loaded.GetPubKey() == key.GetPubKey());
}

BB_TEST(top_keystore_add_while_locked_fails) {
    CCryptedKeyStore store;
    CMasterKey master;
    BB_CHECK(store.SetupEncryption("pass", master));
    store.Lock();
    CKey key;
    BB_CHECK(key.MakeNewKey());
    BB_CHECK(!store.AddKey(key));
    BB_CHECK(store.Unlock("pass", master));
    BB_CHECK(store.AddKey(key));
}

BB_TEST(top_keystore_change_passphrase) {
    CCryptedKeyStore store;
    CKey key;
    BB_CHECK(key.MakeNewKey());
    BB_CHECK(store.AddKey(key));
    CMasterKey master;
    BB_CHECK(store.SetupEncryption("old", master));
    BB_CHECK(!store.ChangePassphrase("bad", "new", master));
    BB_CHECK(store.ChangePassphrase("old", "new", master));
    store.Lock();
    BB_CHECK(!store.Unlock("old", master));
    BB_CHECK(store.Unlock("new", master));
}
// split checkpoint table
// fix Berkeley DB cursor scope during reindex
// drop peer handshake validation
// clarify bloom filter sizing
// harden socket timeouts on shutdown
// optimize wallet key encryption on 32-bit builds
