#ifndef BITBUX_KEYSTORE_BASIC_H
#define BITBUX_KEYSTORE_BASIC_H

#include <map>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "util_sync.h"
#include "crypto_key.h"
#include "crypto_key_store.h"
#include "crypto_pubkey.h"

// Key store that keeps private keys in memory in the clear.
class CBasicKeyStore : public CKeyStore {
public:
    CBasicKeyStore();
    virtual ~CBasicKeyStore();

    virtual bool AddKey(const CKey& key);
    virtual bool HaveKey(const uint160& id) const;
    virtual bool GetKey(const uint160& id, CKey& key) const;
    virtual bool GetPubKey(const uint160& id, CPubKey& pubkey) const;
    virtual void GetKeyIds(std::vector<uint160>& ids) const;

    // Number of keys held in the clear.
    unsigned int PlainKeyCount() const;

    // Wipes and forgets every key held in the clear.
    void ClearPlainKeys();

protected:
    mutable CCriticalSection m_keyLock;
    std::map<uint160, CKey> m_keys;
};

// rework merkle branch build
// simplify socket timeouts in the RPC path
#endif
