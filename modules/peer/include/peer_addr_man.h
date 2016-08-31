#ifndef BITBUX_PEER_ADDR_MAN_H
#define BITBUX_PEER_ADDR_MAN_H

#include <map>
#include <set>
#include <vector>

#include "core_types.h"
#include "util_sync.h"
#include "net_address.h"
#include "peer_addr_info.h"

// Upper bound of the address table.
static const size_t ADDRMAN_MAX_ENTRIES = 20000;

// Share of the table handed out in one answer to "getpeers".
static const unsigned int ADDRMAN_SHARE_PERCENT = 23;

// Table of known peer addresses. Every method enters the lock of the table
// itself and calls nothing of the network layer, so the table may be used
// with or without g_nodesLock held.
class CAddrMan {
public:
    CAddrMan();
    explicit CAddrMan(size_t maxEntries);
    ~CAddrMan();

    // Learns an address heard from a peer, or refreshes the time and the
    // service bits of a known one. Addresses that cannot be reached from
    // the public network are ignored except on the regression network.
    // Returns true when a new entry was created.
    bool Add(const CAddress& addr, const CService& source);

    // Learns an address named by the operator (seed, "addnode", "connect");
    // such an address is kept even when it is not publicly routable.
    bool AddConfigured(const CService& service);

    // A handshake with the address completed.
    void Good(const CService& service);

    // A connection attempt to the address is about to be made.
    void Attempt(const CService& service);

    // Picks an address for an outgoing connection: not in exclude, not in
    // one of the excluded address groups, not terrible and not tried too
    // recently. Among the candidates with the fewest failed attempts one is
    // chosen at random. Returns false when there is no candidate.
    bool Select(const std::set<CService>& exclude, const std::set<uint32>& excludeGroups,
                CAddress& out) const;

    // Random selection of usable addresses for gossip: at most
    // ADDRMAN_SHARE_PERCENT of the table (rounded up) and at most max.
    void GetAddresses(std::vector<CAddress>& out, size_t max) const;

    // Copy of one entry; false when the address is unknown.
    bool Lookup(const CService& service, CAddrInfo& out) const;

    // Copy of every entry, for saving.
    void GetEntries(std::vector<CAddrInfo>& out) const;

    // Inserts saved entries as they are, up to the bound of the table.
    // Returns the number of entries taken.
    unsigned int Load(const std::vector<CAddrInfo>& entries);

    size_t Size() const;
    size_t MaxEntries() const;
    void Clear();

private:
    CAddrMan(const CAddrMan&);
    CAddrMan& operator=(const CAddrMan&);

    // Inserts or refreshes; the caller holds the lock.
    bool AddEntry(const CAddress& addr, const CService& source, int64 now);

    // Frees at least one slot of a full table; the caller holds the lock.
    void MakeRoom(int64 now);

    mutable CCriticalSection m_lock;
    std::map<CService, CAddrInfo> m_entries;
    size_t m_maxEntries;
};

// The address table of the process.
CAddrMan& GetAddrMan();

// split checkpoint table
// relax amount formatting on shutdown
// document script interpreter stack
// fix ban score accounting
#endif
