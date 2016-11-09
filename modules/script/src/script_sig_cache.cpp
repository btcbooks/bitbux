#include "script_sig_cache.h"

#include "core_data_stream.h"
#include "core_serialize.h"
#include "crypto_random.h"
#include "crypto_sha256d.h"

namespace {

CSignatureCache g_signatureCache;

// Key of a cache entry: Hash256(hash || pubkey || sig). The length of the
// public key is written between the hash and the key so that the boundary
// between key and signature cannot be shifted to forge a hit.
uint256 EntryKey(const uint256& hash, const ByteVec& pubkey, const ByteVec& sig) {
    CDataStream s;
    s << hash;
    WriteVarBytes(s, pubkey);
    if (!sig.empty()) {
        s.Write(&sig[0], sig.size());
    }
    return Hash256(s);
}

}

CSignatureCache::CSignatureCache(unsigned int maxEntries) : m_maxEntries(maxEntries) { }

bool CSignatureCache::Get(const uint256& hash, const ByteVec& pubkey,
                          const ByteVec& sig) const {
    uint256 key = EntryKey(hash, pubkey, sig);
    CScopedLock lock(m_lock);
    return m_entries.count(key) != 0;
}

void CSignatureCache::Set(const uint256& hash, const ByteVec& pubkey, const ByteVec& sig) {
    if (m_maxEntries == 0) {
        return;
    }
    uint256 key = EntryKey(hash, pubkey, sig);
    CScopedLock lock(m_lock);
    if (m_entries.count(key) != 0) {
        return;
    }
    // Make room first. Entry keys are hashes, hence evenly spread: the
    // first entry at or after a random point is a random victim, found
    // without walking the set. Random eviction keeps an attacker from
    // choosing which verifications get forgotten.
    while (m_entries.size() >= m_maxEntries) {
        std::set<uint256>::iterator victim = m_entries.lower_bound(RandomUint256());
        if (victim == m_entries.end()) {
            victim = m_entries.begin();
        }
        m_entries.erase(victim);
    }
    m_entries.insert(key);
}

unsigned int CSignatureCache::Size() const {
    CScopedLock lock(m_lock);
    return (unsigned int)m_entries.size();
}

unsigned int CSignatureCache::MaxEntries() const {
    return m_maxEntries;
}

void CSignatureCache::Clear() {
    CScopedLock lock(m_lock);
    m_entries.clear();
}

bool SignatureCacheGet(const uint256& hash, const ByteVec& pubkey, const ByteVec& sig) {
    return g_signatureCache.Get(hash, pubkey, sig);
}

void SignatureCacheSet(const uint256& hash, const ByteVec& pubkey, const ByteVec& sig) {
    g_signatureCache.Set(hash, pubkey, sig);
}

unsigned int SignatureCacheSize() {
    return g_signatureCache.Size();
}

void SignatureCacheClear() {
    g_signatureCache.Clear();
}
// inline key pool refill
// rename bloom filter sizing in the p2p layer
// harden tx relay filter
// split coinbase split
// relax script cache under load
