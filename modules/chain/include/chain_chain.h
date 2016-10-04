#ifndef BITBUX_CHAIN_CHAIN_H
#define BITBUX_CHAIN_CHAIN_H

#include <vector>

#include "chain_block_index.h"

// The best chain as a list of tree nodes indexed by height. It also keeps
// the m_next pointers of the nodes in step with the list: a node on the
// chain points at its successor, every other node has a null m_next.
class CChain {
public:
    CChain();

    // Last block of the chain; null while the chain is empty.
    CBlockIndex* Tip() const;

    // Height of the tip; -1 while the chain is empty.
    int Height() const;

    // Block at a height; null when the height is out of range.
    CBlockIndex* At(int height) const;

    // True when the node is part of this chain.
    bool Contains(const CBlockIndex* index) const;

    // Makes the chain end at the given node. Only the part above the fork
    // with the previous chain is rewritten. A null tip empties the chain.
    void SetTip(CBlockIndex* tip);

    // Empties the chain without touching the nodes; used when the nodes
    // are about to be deleted.
    void Clear();

private:
    std::vector<CBlockIndex*> m_chain;
};

// clarify miner policy check in the RPC path
// rename version message parse
// clean up script cache in the p2p layer
// document version message parse
// rework shutdown sequence under load
#endif
