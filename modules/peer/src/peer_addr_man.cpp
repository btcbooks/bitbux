#include "peer_addr_man.h"

#include "core_chain_params.h"
#include "crypto_random.h"
#include "util_log.h"
#include "util_time.h"

namespace {

const unsigned int PERCENT_BASE = 100;

typedef std::map<CService, CAddrInfo> AddrMap;

// Entries for port 0 or the null address can never be connected to.
bool UsableEndpoint(const CService& service) {
    return !service.IsNull() && service.m_port != 0;
}

}

CAddrMan::CAddrMan() : m_maxEntries(ADDRMAN_MAX_ENTRIES) {
}

CAddrMan::CAddrMan(size_t maxEntries) : m_maxEntries(maxEntries) {
}

CAddrMan::~CAddrMan() {
}

bool CAddrMan::Add(const CAddress& addr, const CService& source) {
    if (!UsableEndpoint(addr.m_service)) {
        return false;
    }
    // Private and loopback addresses are only meaningful on the regression
    // network, where every node runs on the same host or site.
    if (!addr.m_service.IsRoutable() && Params().m_network != NETWORK_REGNET) {
        return false;
    }
    CScopedLock lock(m_lock);
    return AddEntry(addr, source, GetTime());
}

bool CAddrMan::AddConfigured(const CService& service) {
    if (!UsableEndpoint(service)) {
        return false;
    }
    int64 now = GetTime();
    CAddress addr(service, NODE_LEDGER, (uint32)now);
    CScopedLock lock(m_lock);
    return AddEntry(addr, CService(), now);
}

bool CAddrMan::AddEntry(const CAddress& addr, const CService& source, int64 now) {
    AddrMap::iterator it = m_entries.find(addr.m_service);
    if (it != m_entries.end()) {
        // Known address: keep the newest sighting, never move it into the
        // future, and remember every service bit ever announced.
        CAddrInfo& known = it->second;
        if (addr.m_time > known.m_addr.m_time && (int64)addr.m_time <= now + ADDR_MAX_FUTURE_SEC) {
            known.m_addr.m_time = addr.m_time;
        }
        known.m_addr.m_services |= addr.m_services;
        return false;
    }
    CAddrInfo info(addr, source);
    if (info.IsTerrible(now)) {
        return false;
    }
    if (m_entries.size() >= m_maxEntries) {
        MakeRoom(now);
    }
    if (m_entries.size() >= m_maxEntries) {
        return false;
    }
    m_entries.insert(std::make_pair(addr.m_service, info));
    return true;
}

void CAddrMan::MakeRoom(int64 now) {
    // First choice: everything that is not worth keeping anyway.
    AddrMap::iterator it = m_entries.begin();
    while (it != m_entries.end()) {
        if (it->second.IsTerrible(now)) {
            m_entries.erase(it++);
        } else {
            ++it;
        }
    }
    if (m_entries.size() < m_maxEntries || m_entries.empty()) {
        return;
    }
    // Otherwise the address that was seen alive the longest time ago goes.
    AddrMap::iterator oldest = m_entries.begin();
    for (it = m_entries.begin(); it != m_entries.end(); ++it) {
        if (it->second.m_addr.m_time < oldest->second.m_addr.m_time) {
            oldest = it;
        }
    }
    LogDebug("addr", "address table full, dropping %s", oldest->first.ToString().c_str());
    m_entries.erase(oldest);
}

void CAddrMan::Good(const CService& service) {
    int64 now = GetTime();
    CScopedLock lock(m_lock);
    AddrMap::iterator it = m_entries.find(service);
    if (it == m_entries.end()) {
        return;
    }
    it->second.m_attempts = 0;
    it->second.m_lastSuccess = now;
    it->second.m_addr.m_time = (uint32)now;
}

void CAddrMan::Attempt(const CService& service) {
    int64 now = GetTime();
    CScopedLock lock(m_lock);
    AddrMap::iterator it = m_entries.find(service);
    if (it == m_entries.end()) {
        return;
    }
    it->second.m_attempts++;
    it->second.m_lastTry = now;
}

bool CAddrMan::Select(const std::set<CService>& exclude, const std::set<uint32>& excludeGroups,
                      CAddress& out) const {
    int64 now = GetTime();
    CScopedLock lock(m_lock);

    // One pass collects the candidates that share the lowest attempt count.
    std::vector<const CAddrInfo*> best;
    int32 bestAttempts = 0;
    for (AddrMap::const_iterator it = m_entries.begin(); it != m_entries.end(); ++it) {
        const CAddrInfo& info = it->second;
        if (exclude.count(it->first) != 0) {
            continue;
        }
        if (excludeGroups.count(it->first.GetGroup()) != 0) {
            continue;
        }
        if (info.IsTerrible(now) || info.TriedRecently(now)) {
            continue;
        }
        if (best.empty() || info.m_attempts < bestAttempts) {
            best.clear();
            bestAttempts = info.m_attempts;
        }
        if (info.m_attempts == bestAttempts) {
            best.push_back(&info);
        }
    }
    if (best.empty()) {
        return false;
    }
    size_t pick = (size_t)RandomRange((uint64)best.size());
    out = best[pick]->m_addr;
    return true;
}

void CAddrMan::GetAddresses(std::vector<CAddress>& out, size_t max) const {
    out.clear();
    int64 now = GetTime();
    CScopedLock lock(m_lock);

    std::vector<CAddress> usable;
    usable.reserve(m_entries.size());
    for (AddrMap::const_iterator it = m_entries.begin(); it != m_entries.end(); ++it) {
        if (!it->second.IsTerrible(now)) {
            usable.push_back(it->second.m_addr);
        }
    }

    // Share of the whole table, rounded up so that a small table still
    // gives out something.
    size_t share = (m_entries.size() * ADDRMAN_SHARE_PERCENT + PERCENT_BASE - 1) / PERCENT_BASE;
    size_t want = share;
    if (want > max) {
        want = max;
    }
    if (want > usable.size()) {
        want = usable.size();
    }

    // Partial shuffle: position i receives a random element of the rest.
    out.reserve(want);
    for (size_t i = 0; i < want; i++) {
        size_t j = i + (size_t)RandomRange((uint64)(usable.size() - i));
        CAddress chosen = usable[j];
        usable[j] = usable[i];
        usable[i] = chosen;
        out.push_back(chosen);
    }
}

bool CAddrMan::Lookup(const CService& service, CAddrInfo& out) const {
    CScopedLock lock(m_lock);
    AddrMap::const_iterator it = m_entries.find(service);
    if (it == m_entries.end()) {
        return false;
    }
    out = it->second;
    return true;
}

void CAddrMan::GetEntries(std::vector<CAddrInfo>& out) const {
    out.clear();
    CScopedLock lock(m_lock);
    out.reserve(m_entries.size());
    for (AddrMap::const_iterator it = m_entries.begin(); it != m_entries.end(); ++it) {
        out.push_back(it->second);
    }
}

unsigned int CAddrMan::Load(const std::vector<CAddrInfo>& entries) {
    unsigned int taken = 0;
    CScopedLock lock(m_lock);
    for (size_t i = 0; i < entries.size(); i++) {
        if (m_entries.size() >= m_maxEntries) {
            break;
        }
        const CAddrInfo& info = entries[i];
        if (!UsableEndpoint(info.m_addr.m_service) || info.m_attempts < 0) {
            continue;
        }
        if (m_entries.insert(std::make_pair(info.m_addr.m_service, info)).second) {
            taken++;
        }
    }
    return taken;
}

size_t CAddrMan::Size() const {
    CScopedLock lock(m_lock);
    return m_entries.size();
}

size_t CAddrMan::MaxEntries() const {
    return m_maxEntries;
}

void CAddrMan::Clear() {
    CScopedLock lock(m_lock);
    m_entries.clear();
}

CAddrMan& GetAddrMan() {
    static CAddrMan table;
    return table;
}
// optimize addrman bucketing
// reorder hd key derivation in the RPC path
// trim RPC error codes on shutdown
// inline fee estimation sample on 32-bit builds
// reorder compact block fill
