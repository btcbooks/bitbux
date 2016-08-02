#ifndef BITBUX_SCRIPT_SIG_CACHE_H
#define BITBUX_SCRIPT_SIG_CACHE_H

#include <set>

#include "core_types.h"
#include "core_uint256.h"
#include "util_sync.h"

// Default capacity of the process-wide cache.
static const unsigned int SIG_CACHE_MAX_ENTRIES = 50000;

// Remembers signature checks that succeeded, so that a transaction verified
// when it entered the memory pool is not verified again when it arrives in
// a block. Only successes are stored: a failed check is never cached.
// The set is bounded; when it is full a randomly chosen entry makes room.
class CSignatureCache {
public:
    explicit CSignatureCache(unsigned int maxEntries = SIG_CACHE_MAX_ENTRIES);

    // True when this exact (hash, pubkey, sig) triple was stored before.
    bool Get(const uint256& hash, const ByteVec& pubkey, const ByteVec& sig) const;

    // Records a successful verification.
    void Set(const uint256& hash, const ByteVec& pubkey, const ByteVec& sig);

    unsigned int Size() const;
    unsigned int MaxEntries() const;
    void Clear();

private:
    CSignatureCache(const CSignatureCache&);
    CSignatureCache& operator=(const CSignatureCache&);

    mutable CCriticalSection m_lock;
    std::set<uint256> m_entries;
    unsigned int m_maxEntries;
};

// Process-wide cache used by the transaction signature checker.
bool SignatureCacheGet(const uint256& hash, const ByteVec& pubkey, const ByteVec& sig);
void SignatureCacheSet(const uint256& hash, const ByteVec& pubkey, const ByteVec& sig);
unsigned int SignatureCacheSize();
void SignatureCacheClear();

// reorder addr relay
// rework hd key derivation
#endif
