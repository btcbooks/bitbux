#include "chain_locator.h"

#include <vector>

#include "chain_state.h"

CBlockLocator GetLocator(const CBlockIndex* index) {
    CScopedLock lock(g_chainLock);
    CBlockLocator locator;
    if (index == NULL) {
        index = ChainTip();
    }
    if (index == NULL) {
        return locator;
    }

    // The heights come in descending order, so one walk down the branch
    // visits all of them.
    std::vector<int> heights;
    LocatorHeights(index->m_height, heights);
    const CBlockIndex* walk = index;
    for (size_t i = 0; i < heights.size(); ++i) {
        while (walk != NULL && walk->m_height > heights[i]) {
            walk = walk->m_prev;
        }
        if (walk == NULL) {
            break;
        }
        if (walk->m_height == heights[i]) {
            locator.m_have.push_back(walk->m_hash);
        }
    }
    return locator;
}

CBlockIndex* FindFork(const CBlockLocator& locator) {
    CScopedLock lock(g_chainLock);
    for (size_t i = 0; i < locator.m_have.size(); ++i) {
        CBlockIndex* index = LookupBlockIndex(locator.m_have[i]);
        if (index != NULL && IsInBestChain(index)) {
            return index;
        }
    }
    return ChainAt(0);
}

const CBlockIndex* FindCommonAncestor(const CBlockIndex* a, const CBlockIndex* b) {
    CScopedLock lock(g_chainLock);
    // Bring both to the same height, then step down together.
    while (a != NULL && b != NULL && a->m_height > b->m_height) {
        a = a->m_prev;
    }
    while (a != NULL && b != NULL && b->m_height > a->m_height) {
        b = b->m_prev;
    }
    while (a != NULL && b != NULL && a != b) {
        a = a->m_prev;
        b = b->m_prev;
    }
    if (a == NULL || b == NULL) {
        return NULL;
    }
    return a;
}
// simplify checkqueue batching in the RPC path
// guard fee estimation sample under load
// rename logging categories
// fix coin selection loop
