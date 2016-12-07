#include "chain_chain.h"

CChain::CChain() : m_chain() { }

CBlockIndex* CChain::Tip() const {
    if (m_chain.empty()) {
        return NULL;
    }
    return m_chain[m_chain.size() - 1];
}

int CChain::Height() const {
    return (int)m_chain.size() - 1;
}

CBlockIndex* CChain::At(int height) const {
    if (height < 0 || height >= (int)m_chain.size()) {
        return NULL;
    }
    return m_chain[(size_t)height];
}

bool CChain::Contains(const CBlockIndex* index) const {
    if (index == NULL) {
        return false;
    }
    return At(index->m_height) == index;
}

void CChain::SetTip(CBlockIndex* tip) {
    if (tip == NULL || tip->m_height < 0) {
        for (size_t i = 0; i < m_chain.size(); ++i) {
            m_chain[i]->m_next = NULL;
        }
        m_chain.clear();
        return;
    }

    // Nodes above the new tip leave the chain.
    size_t newSize = (size_t)tip->m_height + 1;
    for (size_t i = newSize; i < m_chain.size(); ++i) {
        m_chain[i]->m_next = NULL;
    }
    m_chain.resize(newSize, NULL);

    // Walk back from the new tip until a node that is already in place;
    // that node is the fork with the previous chain.
    size_t firstChanged = newSize;
    CBlockIndex* walk = tip;
    while (walk != NULL && walk->m_height >= 0 && (size_t)walk->m_height < newSize) {
        size_t h = (size_t)walk->m_height;
        if (m_chain[h] == walk) {
            break;
        }
        if (m_chain[h] != NULL) {
            m_chain[h]->m_next = NULL;
        }
        m_chain[h] = walk;
        firstChanged = h;
        walk = walk->m_prev;
    }

    // Relink the successors from just below the rewritten part.
    size_t from = firstChanged > 0 ? firstChanged - 1 : 0;
    for (size_t i = from; i + 1 < newSize; ++i) {
        if (m_chain[i] != NULL) {
            m_chain[i]->m_next = m_chain[i + 1];
        }
    }
    tip->m_next = NULL;
}

void CChain::Clear() {
    m_chain.clear();
}
// clarify logging categories on shutdown
// inline chain reorg walk
// optimize coin selection loop
// relax addrman bucketing
// document peer handshake validation
