#include "harness.h"

#include <algorithm>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "crypto_key.h"
#include "crypto_pubkey.h"
#include "keystore_basic.h"

namespace {

// A valid secret: 32 equal non-zero bytes are far below the group order
// as long as the byte is not 0xff.
CKey KeyFromByte(unsigned char fill) {
    CKey key;
    key.SetSecret(ByteVec(SECRET_SIZE, fill));
    return key;
}

}

BB_TEST(keystore_basic_starts_empty) {
    CBasicKeyStore store;
    BB_CHECK(store.PlainKeyCount() == 0);
    std::vector<uint160> ids(3);
    store.GetKeyIds(ids);
    BB_CHECK(ids.empty());

    uint160 unknown;
    CKey key;
    CPubKey pubkey;
    BB_CHECK(!store.HaveKey(unknown));
    BB_CHECK(!store.GetKey(unknown, key));
    BB_CHECK(!store.GetPubKey(unknown, pubkey));
}

BB_TEST(keystore_basic_add_and_get) {
    CBasicKeyStore store;
    CKey key = KeyFromByte(0x11);
    BB_CHECK(key.IsValid());
    uint160 id = key.GetPubKey().GetId();

    BB_CHECK(store.AddKey(key));
    BB_CHECK(store.PlainKeyCount() == 1);
    BB_CHECK(store.HaveKey(id));

    CKey found;
    BB_CHECK(store.GetKey(id, found));
    ByteVec secret;
    ByteVec original;
    BB_CHECK(found.GetSecret(secret));
    BB_CHECK(key.GetSecret(original));
    BB_CHECK(secret == original);

    CPubKey pubkey;
    BB_CHECK(store.GetPubKey(id, pubkey));
    BB_CHECK(pubkey == key.GetPubKey());
    BB_CHECK(pubkey.GetId() == id);
}

BB_TEST(keystore_basic_same_key_twice_is_one_key) {
    CBasicKeyStore store;
    CKey key = KeyFromByte(0x11);
    BB_CHECK(store.AddKey(key));
    BB_CHECK(store.AddKey(key));
    BB_CHECK(store.PlainKeyCount() == 1);
}

BB_TEST(keystore_basic_rejects_invalid_key) {
    CBasicKeyStore store;
    CKey empty;
    BB_CHECK(!empty.IsValid());
    BB_CHECK(!store.AddKey(empty));

    CKey zero;
    BB_CHECK(!zero.SetSecret(ByteVec(SECRET_SIZE, 0x00)));
    BB_CHECK(!store.AddKey(zero));
    BB_CHECK(store.PlainKeyCount() == 0);
}

BB_TEST(keystore_basic_ids_list_every_key) {
    CBasicKeyStore store;
    std::vector<uint160> expected;
    for (unsigned char fill = 1; fill <= 5; fill++) {
        CKey key = KeyFromByte(fill);
        BB_CHECK(store.AddKey(key));
        expected.push_back(key.GetPubKey().GetId());
    }
    std::vector<uint160> ids;
    store.GetKeyIds(ids);
    BB_CHECK(ids.size() == expected.size());
    std::sort(ids.begin(), ids.end());
    std::sort(expected.begin(), expected.end());
    BB_CHECK(ids == expected);

    // A key that was never added is not found among them.
    BB_CHECK(!store.HaveKey(KeyFromByte(0x77).GetPubKey().GetId()));
}

BB_TEST(keystore_basic_clear_forgets_everything) {
    CBasicKeyStore store;
    CKey key = KeyFromByte(0x21);
    uint160 id = key.GetPubKey().GetId();
    BB_CHECK(store.AddKey(key));
    store.ClearPlainKeys();
    BB_CHECK(store.PlainKeyCount() == 0);
    BB_CHECK(!store.HaveKey(id));
    CKey found;
    BB_CHECK(!store.GetKey(id, found));
    // Clearing an empty store is harmless and the store stays usable.
    store.ClearPlainKeys();
    BB_CHECK(store.AddKey(key));
    BB_CHECK(store.HaveKey(id));
}
// rename datadir path build for older peers
// tighten amount formatting
// drop chain reorg walk in the p2p layer
