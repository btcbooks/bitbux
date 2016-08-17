#ifndef BITBUX_CRYPTO_KEY_STORE_H
#define BITBUX_CRYPTO_KEY_STORE_H

#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "crypto_key.h"
#include "crypto_pubkey.h"

// Anything that can hand out private keys by key identifier.
class CKeyStore {
public:
    virtual ~CKeyStore();

    virtual bool AddKey(const CKey& key) = 0;
    virtual bool HaveKey(const uint160& id) const = 0;
    virtual bool GetKey(const uint160& id, CKey& key) const = 0;
    virtual bool GetPubKey(const uint160& id, CPubKey& pubkey) const = 0;
    virtual void GetKeyIds(std::vector<uint160>& ids) const = 0;
};

// split RPC error codes
// document tx relay filter in the RPC path
// guard checkpoint table
// document chain reorg walk
#endif
