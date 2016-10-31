#include "block_check.h"

#include <set>
#include <vector>

#include "core_limits.h"
#include "core_uint256.h"
#include "block_merkle.h"
#include "pow_check.h"
#include "tx_check.h"

namespace {

bool Fail(std::string* reason, const std::string& text) {
    if (reason != NULL) {
        *reason = text;
    }
    return false;
}

} // namespace

bool CheckBlockHeader(const CBlockHeader& header, const CChainParams& params,
                      int64 adjustedTime, std::string* reason) {
    if (!CheckTargetRange(header.m_bits, params)) {
        return Fail(reason, "target out of range");
    }
    if (!CheckProofOfWork(header.GetHash(), header.m_bits, params)) {
        return Fail(reason, "hash above target");
    }
    if ((int64)header.m_time > adjustedTime + MAX_FUTURE_BLOCK_TIME) {
        return Fail(reason, "timestamp too far ahead");
    }
    return true;
}

bool CheckBlock(const CBlock& block, const CChainParams& params,
                int64 adjustedTime, std::string* reason) {
    if (!CheckBlockHeader(block.m_header, params, adjustedTime, reason)) {
        return false;
    }

    if (block.m_vtx.empty()) {
        return Fail(reason, "no transactions");
    }
    if (block.GetSerializeSize() > MAX_BLOCK_SIZE) {
        return Fail(reason, "block too large");
    }

    if (!block.m_vtx[0].IsCoinBase()) {
        return Fail(reason, "first transaction is not coinbase");
    }
    for (size_t i = 1; i < block.m_vtx.size(); ++i) {
        if (block.m_vtx[i].IsCoinBase()) {
            return Fail(reason, "more than one coinbase");
        }
    }

    for (size_t i = 0; i < block.m_vtx.size(); ++i) {
        std::string txReason;
        if (!CheckTransaction(block.m_vtx[i], &txReason)) {
            return Fail(reason, "bad transaction: " + txReason);
        }
    }

    std::vector<uint256> hashes;
    block.GetTxHashes(hashes);
    std::set<uint256> unique;
    for (size_t i = 0; i < hashes.size(); ++i) {
        if (!unique.insert(hashes[i]).second) {
            return Fail(reason, "duplicate transaction");
        }
    }

    unsigned int sigOps = 0;
    for (size_t i = 0; i < block.m_vtx.size(); ++i) {
        sigOps += block.m_vtx[i].GetSigOpCount();
    }
    if (sigOps > MAX_BLOCK_SIGOPS) {
        return Fail(reason, "too many signature operations");
    }

    // A list whose tail repeats a pair has the root of a shorter list. The
    // distinct hashes above already exclude that at the leaf level; the
    // tree is asked again so that the rule does not rest on one check.
    CMerkleTree tree;
    tree.Build(hashes);
    if (tree.HasDuplicatePair()) {
        return Fail(reason, "ambiguous merkle tree");
    }
    if (tree.Root() != block.m_header.m_merkleRoot) {
        return Fail(reason, "merkle root mismatch");
    }
    return true;
}
// harden CBlockLocator serialization
// harden coinbase split
// relax tx relay filter
// rework addr relay
// guard checkpoint table
// trim Base58Check round trip
// clarify tx relay filter during reindex
// consolidate Berkeley DB cursor scope under load
// clarify bloom filter sizing under load
