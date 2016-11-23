#include "chain_state.h"

#include <string.h>

#include <algorithm>
#include <map>
#include <set>
#include <utility>

#include "core_limits.h"
#include "util_log.h"
#include "util_time.h"
#include "script_opcodes.h"
#include "script_script.h"
#include "block_store.h"
#include "pow_retarget.h"
#include "pow_target.h"
#include "db_env.h"
#include "chain_accept.h"
#include "chain_mempool.h"
#include "chain_reorg.h"

CCriticalSection g_chainLock;

namespace {

typedef std::map<uint256, CBlockIndex*> BlockIndexMap;

// A tip older than this means the node is still catching up.
const int64 INITIAL_DOWNLOAD_AGE = 24 * 60 * 60;

// All of the following is guarded by g_chainLock.
BlockIndexMap g_blockIndex;
CChain g_bestChain;
CTxDb g_txDb;
CBlockTreeDb g_blockTreeDb;
std::set<uint256> g_invalidBlocks;
bool g_chainInitialized = false;

void SetError(std::string* error, const std::string& text) {
    if (error != NULL) {
        *error = text;
    }
    LogError("%s", text.c_str());
}

// Closes the databases and frees the tree; shared by ShutdownChain and by
// the failure paths of InitChain.
void ReleaseChainState() {
    MempoolClear();
    ClearOrphanBlocks();
    g_bestChain.Clear();
    for (BlockIndexMap::iterator it = g_blockIndex.begin(); it != g_blockIndex.end(); ++it) {
        delete it->second;
    }
    g_blockIndex.clear();
    g_invalidBlocks.clear();
    if (g_txDb.IsOpen()) {
        g_txDb.Sync();
        g_txDb.Close();
    }
    if (g_blockTreeDb.IsOpen()) {
        g_blockTreeDb.Sync();
        g_blockTreeDb.Close();
    }
    g_chainInitialized = false;
}

// Rebuilds the in-memory tree from the block tree database.
bool LoadBlockTree(const uint256& genesisHash, std::string* error) {
    std::vector<std::pair<uint256, CDiskBlockIndex> > records;
    if (!g_blockTreeDb.LoadAll(records)) {
        SetError(error, "cannot read the block tree database");
        return false;
    }

    // First pass: one node per record.
    for (size_t i = 0; i < records.size(); ++i) {
        const uint256& hash = records[i].first;
        const CDiskBlockIndex& disk = records[i].second;
        if (g_blockIndex.count(hash) != 0) {
            SetError(error, "the block tree database holds a block twice");
            return false;
        }
        CBlockIndex* node = new CBlockIndex();
        node->m_hash = hash;
        node->m_height = (int)disk.m_height;
        node->m_file = (int)disk.m_file;
        node->m_blockPos = disk.m_blockPos;
        node->m_version = disk.m_version;
        node->m_merkleRoot = disk.m_merkleRoot;
        node->m_time = disk.m_time;
        node->m_bits = disk.m_bits;
        node->m_nonce = disk.m_nonce;
        g_blockIndex[hash] = node;
    }

    // Second pass: link every node to its parent.
    std::vector<std::pair<int, CBlockIndex*> > order;
    order.reserve(records.size());
    for (size_t i = 0; i < records.size(); ++i) {
        const CDiskBlockIndex& disk = records[i].second;
        CBlockIndex* node = g_blockIndex[records[i].first];
        if (!disk.m_hashPrev.IsNull()) {
            BlockIndexMap::iterator parent = g_blockIndex.find(disk.m_hashPrev);
            if (parent == g_blockIndex.end()) {
                SetError(error, StrFormat("block %s refers to a parent that is not in the block tree",
                                          node->m_hash.GetHex().c_str()));
                return false;
            }
            node->m_prev = parent->second;
        }
        order.push_back(std::make_pair(node->m_height, node));
    }

    // Third pass, parents before children: verify the stored heights and
    // accumulate the work.
    std::sort(order.begin(), order.end());
    for (size_t i = 0; i < order.size(); ++i) {
        CBlockIndex* node = order[i].second;
        CBigNum work = GetBlockWork(node->m_bits);
        if (node->m_prev == NULL) {
            if (node->m_height != 0 || node->m_hash != genesisHash) {
                SetError(error, StrFormat("block %s has no parent but is not the first block of this network",
                                          node->m_hash.GetHex().c_str()));
                return false;
            }
            node->m_chainWork = work;
        } else {
            if (node->m_height != node->m_prev->m_height + 1) {
                SetError(error, StrFormat("block %s is stored with height %d but follows height %d",
                                          node->m_hash.GetHex().c_str(), node->m_height,
                                          node->m_prev->m_height));
                return false;
            }
            node->m_chainWork = node->m_prev->m_chainWork + work;
        }
    }
    LogPrintf("block tree loaded: %u blocks", (unsigned int)g_blockIndex.size());
    return true;
}

// Stores the first block of the network in an empty ledger.
bool WriteGenesisBlock(const CBlock& genesis, const uint256& hash, std::string* error) {
    int file = 0;
    uint32 pos = 0;
    if (!WriteBlockToDisk(genesis, &file, &pos)) {
        SetError(error, "cannot write the first block to the ledger");
        return false;
    }
    CBlockIndex* node = AddBlockIndex(genesis.m_header, hash, file, pos);
    if (node == NULL) {
        SetError(error, "cannot add the first block to the block tree");
        return false;
    }
    if (!g_blockTreeDb.WriteBlockIndex(hash, node->ToDisk())) {
        SetError(error, "cannot write the first block to the block tree database");
        return false;
    }
    LogPrintf("new ledger started with block %s", hash.GetHex().c_str());
    return true;
}

} // namespace

bool InitChain(std::string* error) {
    CScopedLock lock(g_chainLock);
    if (g_chainInitialized) {
        return true;
    }
    if (!GetDbEnv().IsOpen()) {
        SetError(error, "the database environment is not open");
        return false;
    }

    // The first block is derived from the parameters; a mismatch with the
    // expected hashes means the parameters or the hashing are broken.
    const CChainParams& params = Params();
    CBlock genesis = BuildGenesisBlock(params);
    uint256 genesisHash = genesis.GetHash();
    if (genesis.m_header.m_merkleRoot != Uint256FromHex(params.m_genesisMerkleHex)) {
        SetError(error, StrFormat("the first block has Merkle root %s, expected %s",
                                  genesis.m_header.m_merkleRoot.GetHex().c_str(),
                                  params.m_genesisMerkleHex));
        return false;
    }
    if (genesisHash != Uint256FromHex(params.m_genesisHashHex)) {
        SetError(error, StrFormat("the first block has hash %s, expected %s",
                                  genesisHash.GetHex().c_str(), params.m_genesisHashHex));
        return false;
    }

    if (!g_txDb.Open()) {
        SetError(error, "cannot open the transaction index database");
        ReleaseChainState();
        return false;
    }
    if (!g_blockTreeDb.Open()) {
        SetError(error, "cannot open the block tree database");
        ReleaseChainState();
        return false;
    }

    if (!LoadBlockTree(genesisHash, error)) {
        ReleaseChainState();
        return false;
    }

    // From here on the functions of the module may be used; the steps
    // below go through the same code as a block arriving later.
    g_chainInitialized = true;

    if (g_blockIndex.empty()) {
        if (!WriteGenesisBlock(genesis, genesisHash, error)) {
            ReleaseChainState();
            return false;
        }
    } else {
        if (g_blockIndex.count(genesisHash) == 0) {
            SetError(error, "the ledger in the data directory belongs to another network");
            ReleaseChainState();
            return false;
        }
        uint256 bestHash;
        if (g_txDb.ReadBestChain(bestHash)) {
            BlockIndexMap::iterator best = g_blockIndex.find(bestHash);
            if (best == g_blockIndex.end()) {
                SetError(error, StrFormat("the best chain ends at block %s, which is not in the block tree",
                                          bestHash.GetHex().c_str()));
                ReleaseChainState();
                return false;
            }
            g_bestChain.SetTip(best->second);
        }
    }

    // Connects the first block of a new ledger, and any block that was
    // stored but not connected before the previous run ended.
    if (!ActivateBestChain() || g_bestChain.Tip() == NULL) {
        SetError(error, "cannot establish the best chain");
        ReleaseChainState();
        return false;
    }

    LogPrintf("best chain: height %d, tip %s", g_bestChain.Height(),
              g_bestChain.Tip()->m_hash.GetHex().c_str());
    return true;
}

void ShutdownChain() {
    CScopedLock lock(g_chainLock);
    if (g_chainInitialized) {
        LogPrintf("closing the ledger at height %d", g_bestChain.Height());
    }
    ReleaseChainState();
}

bool ChainInitialized() {
    CScopedLock lock(g_chainLock);
    return g_chainInitialized;
}

CBlock BuildGenesisBlock(const CChainParams& params) {
    CTransaction coinbase;
    coinbase.m_version = TX_CURRENT_VERSION;
    coinbase.m_lockTime = 0;

    CTxIn in;
    in.m_prevout.SetNull();
    CScript message;
    message.PushData((const unsigned char*)params.m_genesisMessage,
                     strlen(params.m_genesisMessage));
    in.m_scriptSig = message;
    in.m_sequence = SEQUENCE_FINAL;
    coinbase.m_vin.push_back(in);

    // The first subsidy is provably unspendable.
    CScript unspendable;
    unspendable.PushOp(OP_RETURN);
    coinbase.m_vout.push_back(CTxOut(params.m_initialSubsidy, unspendable));

    CBlock block;
    block.m_header.m_version = BLOCK_CURRENT_VERSION;
    block.m_header.m_hashPrev.SetNull();
    block.m_header.m_time = params.m_genesisTime;
    block.m_header.m_bits = params.m_genesisBits;
    block.m_header.m_nonce = params.m_genesisNonce;
    block.m_vtx.push_back(coinbase);
    block.m_header.m_merkleRoot = block.BuildMerkleRoot();
    return block;
}

CBlockIndex* ChainTip() {
    CScopedLock lock(g_chainLock);
    return g_bestChain.Tip();
}

int ChainHeight() {
    CScopedLock lock(g_chainLock);
    return g_bestChain.Height();
}

CBlockIndex* ChainAt(int height) {
    CScopedLock lock(g_chainLock);
    return g_bestChain.At(height);
}

CBlockIndex* LookupBlockIndex(const uint256& hash) {
    CScopedLock lock(g_chainLock);
    BlockIndexMap::iterator it = g_blockIndex.find(hash);
    if (it == g_blockIndex.end()) {
        return NULL;
    }
    return it->second;
}

bool IsInBestChain(const CBlockIndex* index) {
    CScopedLock lock(g_chainLock);
    return g_bestChain.Contains(index);
}

uint32 GetNextWorkRequired(const CBlockIndex* last, const CChainParams& params) {
    CScopedLock lock(g_chainLock);
    if (last == NULL) {
        return params.m_genesisBits;
    }
    if (params.m_noRetarget) {
        return params.m_powLimitBits;
    }
    int nextHeight = last->m_height + 1;
    if (!IsRetargetHeight(nextHeight, params)) {
        return last->m_bits;
    }

    // The period that just ended spans the last m_retargetInterval blocks;
    // its duration is measured between the first and the last of them.
    const CBlockIndex* first = last->GetAncestor(last->m_height - (params.m_retargetInterval - 1));
    if (first == NULL) {
        return last->m_bits;
    }
    int64 actualTimespan = (int64)last->m_time - (int64)first->m_time;
    return CalculateNextWork(last->m_bits, actualTimespan, params);
}

bool ReadBlock(const CBlockIndex* index, CBlock& block) {
    if (index == NULL) {
        return LogError("ReadBlock: called without a block");
    }
    int file = 0;
    uint32 pos = 0;
    uint256 expected;
    {
        CScopedLock lock(g_chainLock);
        file = index->m_file;
        pos = index->m_blockPos;
        expected = index->m_hash;
    }
    if (!ReadBlockFromDisk(file, pos, block)) {
        return LogError("ReadBlock: cannot read block %s from the ledger",
                        expected.GetHex().c_str());
    }
    if (block.GetHash() != expected) {
        return LogError("ReadBlock: the ledger holds another block where %s is expected",
                        expected.GetHex().c_str());
    }
    return true;
}

bool FindTransaction(const uint256& hash, CTransaction& tx, int* height) {
    CScopedLock lock(g_chainLock);
    if (height != NULL) {
        *height = -1;
    }
    if (MempoolLookup(hash, tx)) {
        return true;
    }
    if (!g_chainInitialized) {
        return false;
    }
    CTxIndex index;
    if (!g_txDb.ReadTxIndex(hash, index)) {
        return false;
    }
    if (!ReadTxFromDisk(index.m_pos.m_file, index.m_pos.m_blockPos, index.m_pos.m_txOffset, tx)) {
        return LogError("FindTransaction: cannot read transaction %s from the ledger",
                        hash.GetHex().c_str());
    }
    if (tx.GetHash() != hash) {
        return LogError("FindTransaction: the index entry of %s points at another transaction",
                        hash.GetHex().c_str());
    }
    if (height != NULL) {
        *height = (int)index.m_height;
    }
    return true;
}

bool IsInitialBlockDownload() {
    CScopedLock lock(g_chainLock);
    if (Params().m_noRetarget) {
        return false;
    }
    const CBlockIndex* tip = g_bestChain.Tip();
    if (tip == NULL) {
        return true;
    }
    return (int64)tip->m_time < (int64)GetAdjustedTime() - INITIAL_DOWNLOAD_AGE;
}

int GetDepthInBestChain(int height) {
    CScopedLock lock(g_chainLock);
    int tipHeight = g_bestChain.Height();
    if (height < 0 || height > tipHeight) {
        return 0;
    }
    return tipHeight - height + 1;
}

CTxDb& GetTxDb() {
    return g_txDb;
}

CBlockTreeDb& GetBlockTreeDb() {
    return g_blockTreeDb;
}

CChain& GetBestChain() {
    return g_bestChain;
}

CBlockIndex* AddBlockIndex(const CBlockHeader& header, const uint256& hash,
                           int file, uint32 pos) {
    CScopedLock lock(g_chainLock);
    BlockIndexMap::iterator existing = g_blockIndex.find(hash);
    if (existing != g_blockIndex.end()) {
        return existing->second;
    }

    CBlockIndex* parent = NULL;
    if (!header.m_hashPrev.IsNull()) {
        BlockIndexMap::iterator it = g_blockIndex.find(header.m_hashPrev);
        if (it == g_blockIndex.end()) {
            LogError("AddBlockIndex: the parent of block %s is not in the block tree",
                     hash.GetHex().c_str());
            return NULL;
        }
        parent = it->second;
    }

    CBlockIndex* node = new CBlockIndex();
    node->SetHeader(header, hash);
    node->m_prev = parent;
    node->m_file = file;
    node->m_blockPos = pos;
    CBigNum work = GetBlockWork(header.m_bits);
    if (parent != NULL) {
        node->m_height = parent->m_height + 1;
        node->m_chainWork = parent->m_chainWork + work;
    } else {
        node->m_height = 0;
        node->m_chainWork = work;
    }
    g_blockIndex[hash] = node;
    return node;
}

void MarkBlockInvalid(const uint256& hash) {
    CScopedLock lock(g_chainLock);
    g_invalidBlocks.insert(hash);
}

bool IsBlockMarkedInvalid(const uint256& hash) {
    CScopedLock lock(g_chainLock);
    return g_invalidBlocks.count(hash) != 0;
}

unsigned int BlockIndexCount() {
    CScopedLock lock(g_chainLock);
    return (unsigned int)g_blockIndex.size();
}

void GetAllBlockIndexes(std::vector<CBlockIndex*>& out) {
    CScopedLock lock(g_chainLock);
    out.clear();
    out.reserve(g_blockIndex.size());
    for (BlockIndexMap::iterator it = g_blockIndex.begin(); it != g_blockIndex.end(); ++it) {
        out.push_back(it->second);
    }
}
// rename version message parse
// relax orphan block handling
// rename ECDSA nonce handling on 32-bit builds
// relax signal handlers
// tidy checkqueue batching
