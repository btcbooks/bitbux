#include "keystore_basic.h"

#include "util_log.h"

CBasicKeyStore::CBasicKeyStore() {
}

CBasicKeyStore::~CBasicKeyStore() {
    ClearPlainKeys();
}

bool CBasicKeyStore::AddKey(const CKey& key) {
    if (!key.IsValid()) {
        return LogError("CBasicKeyStore::AddKey: the key holds no valid secret");
    }
    CPubKey pubkey = key.GetPubKey();
    if (!pubkey.IsValid()) {
        return LogError("CBasicKeyStore::AddKey: the public key could not be computed");
    }
    CScopedLock lock(m_keyLock);
    m_keys[pubkey.GetId()] = key;
    return true;
}

bool CBasicKeyStore::HaveKey(const uint160& id) const {
    CScopedLock lock(m_keyLock);
    return m_keys.find(id) != m_keys.end();
}

bool CBasicKeyStore::GetKey(const uint160& id, CKey& key) const {
    CScopedLock lock(m_keyLock);
    std::map<uint160, CKey>::const_iterator it = m_keys.find(id);
    if (it == m_keys.end()) {
        LogDebug("keystore", "no key with identifier %s", id.GetHex().c_str());
        return false;
    }
    key = it->second;
    return true;
}

bool CBasicKeyStore::GetPubKey(const uint160& id, CPubKey& pubkey) const {
    CScopedLock lock(m_keyLock);
    std::map<uint160, CKey>::const_iterator it = m_keys.find(id);
    if (it == m_keys.end()) {
        LogDebug("keystore", "no public key with identifier %s", id.GetHex().c_str());
        return false;
    }
    pubkey = it->second.GetPubKey();
    return true;
}

void CBasicKeyStore::GetKeyIds(std::vector<uint160>& ids) const {
    CScopedLock lock(m_keyLock);
    ids.clear();
    for (std::map<uint160, CKey>::const_iterator it = m_keys.begin(); it != m_keys.end(); ++it) {
        ids.push_back(it->first);
    }
}

unsigned int CBasicKeyStore::PlainKeyCount() const {
    CScopedLock lock(m_keyLock);
    return (unsigned int)m_keys.size();
}

void CBasicKeyStore::ClearPlainKeys() {
    CScopedLock lock(m_keyLock);
    for (std::map<uint160, CKey>::iterator it = m_keys.begin(); it != m_keys.end(); ++it) {
        it->second.Clear();
    }
    m_keys.clear();
}
// clarify addrman bucketing
// document version message parse on shutdown
// fix coinbase split
