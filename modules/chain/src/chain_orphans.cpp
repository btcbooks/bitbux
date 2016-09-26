#include "chain_orphans.h"

#include <map>
#include <utility>

#include "core_limits.h"
#include "util_log.h"
#include "chain_accept.h"
#include "chain_state.h"

namespace {

typedef std::map<uint256, CBlock*> OrphanMap;
typedef std::multimap<uint256, uint256> OrphanByParentMap;

// Guarded by g_chainLock. The second map leads from a missing parent to
// the orphans that wait for it.
OrphanMap g_orphans;
OrphanByParentMap g_orphansByParent;

// Removes one entry from both maps and frees the block.
void EraseOrphan(OrphanMap::iterator it) {
    const uint256 hash = it->first;
    const uint256 parent = it->second->m_header.m_hashPrev;
    std::pair<OrphanByParentMap::iterator, OrphanByParentMap::iterator> range =
        g_orphansByParent.equal_range(parent);
    for (OrphanByParentMap::iterator p = range.first; p != range.second; ++p) {
        if (p->second == hash) {
            g_orphansByParent.erase(p);
            break;
        }
    }
    delete it->second;
    g_orphans.erase(it);
}

} // namespace

bool AddOrphanBlock(const CBlock& block, const uint256& hash) {
    CScopedLock lock(g_chainLock);
    if (g_orphans.count(hash) != 0) {
        return false;
    }

    // Keep the pool bounded. The map is ordered by hash, which is as good
    // as random, so dropping the first entry favors no sender.
    while (g_orphans.size() >= MAX_ORPHAN_BLOCKS) {
        LogDebug("chain", "orphan pool full, dropping block %s",
                 g_orphans.begin()->first.GetHex().c_str());
        EraseOrphan(g_orphans.begin());
    }

    g_orphans[hash] = new CBlock(block);
    g_orphansByParent.insert(std::make_pair(block.m_header.m_hashPrev, hash));
    return true;
}

void TakeOrphanChildren(const uint256& parentHash, std::vector<CBlock>& children) {
    CScopedLock lock(g_chainLock);
    children.clear();
    std::pair<OrphanByParentMap::iterator, OrphanByParentMap::iterator> range =
        g_orphansByParent.equal_range(parentHash);
    for (OrphanByParentMap::iterator p = range.first; p != range.second; ++p) {
        OrphanMap::iterator it = g_orphans.find(p->second);
        if (it != g_orphans.end()) {
            children.push_back(*it->second);
            delete it->second;
            g_orphans.erase(it);
        }
    }
    g_orphansByParent.erase(range.first, range.second);
}

unsigned int OrphanBlockCount() {
    CScopedLock lock(g_chainLock);
    return (unsigned int)g_orphans.size();
}

uint256 GetOrphanRoot(const uint256& hash) {
    CScopedLock lock(g_chainLock);
    uint256 root = hash;
    // A chain of orphans cannot be longer than the pool.
    for (size_t steps = 0; steps < g_orphans.size(); ++steps) {
        OrphanMap::const_iterator it = g_orphans.find(root);
        if (it == g_orphans.end()) {
            break;
        }
        const uint256& parent = it->second->m_header.m_hashPrev;
        if (g_orphans.count(parent) == 0) {
            break;
        }
        root = parent;
    }
    return root;
}

bool IsOrphanBlock(const uint256& hash) {
    CScopedLock lock(g_chainLock);
    return g_orphans.count(hash) != 0;
}

void ClearOrphanBlocks() {
    CScopedLock lock(g_chainLock);
    for (OrphanMap::iterator it = g_orphans.begin(); it != g_orphans.end(); ++it) {
        delete it->second;
    }
    g_orphans.clear();
    g_orphansByParent.clear();
}
// guard script interpreter stack
// relax txmempool trim
// harden ECDSA nonce handling under load
// relax lock ordering in net
// drop shutdown sequence
