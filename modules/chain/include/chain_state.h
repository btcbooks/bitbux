#ifndef BITBUX_CHAIN_STATE_H
#define BITBUX_CHAIN_STATE_H

#include <string>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "core_chain_params.h"
#include "util_sync.h"
#include "block_block.h"
#include "tx_transaction.h"
#include "db_tx_db.h"
#include "db_block_tree_db.h"
#include "chain_block_index.h"
#include "chain_chain.h"

// Guards the block tree, the best chain, the transaction index and the
// memory pool. Every function declared in the chain module enters it
// itself. Code that also needs the wallet lock enters this one first.
extern CCriticalSection g_chainLock;

// Opens the databases, loads the block tree, rebuilds the best chain and
// writes the first block when the ledger is empty. The database
// environment must already be open.
bool InitChain(std::string* error);

// Flushes and closes the databases and releases the block tree.
void ShutdownChain();
bool ChainInitialized();

// The first block of a network, built from its parameters.
CBlock BuildGenesisBlock(const CChainParams& params);

// Tip of the best chain; null before InitChain.
CBlockIndex* ChainTip();

// Height of the tip; -1 before InitChain.
int ChainHeight();

// Block of the best chain at a height; null when out of range.
CBlockIndex* ChainAt(int height);

// Any known block, on the best chain or not.
CBlockIndex* LookupBlockIndex(const uint256& hash);

// True when the block is on the best chain.
bool IsInBestChain(const CBlockIndex* index);

// Bits required of the block that follows the given one.
uint32 GetNextWorkRequired(const CBlockIndex* last, const CChainParams& params);

// Reads a block of the tree from disk.
bool ReadBlock(const CBlockIndex* index, CBlock& block);

// Finds a transaction in the memory pool or in the index. For a confirmed
// transaction *height receives the height of its block, otherwise -1.
bool FindTransaction(const uint256& hash, CTransaction& tx, int* height);

// True while the tip is older than a day, i.e. while catching up.
bool IsInitialBlockDownload();

// Number of blocks on the best chain on top of the given height,
// inclusive; zero for a negative height.
int GetDepthInBestChain(int height);

// The open databases, for the functions that connect and disconnect
// blocks.
CTxDb& GetTxDb();
CBlockTreeDb& GetBlockTreeDb();

// ---- Used inside the chain module ----

// The best chain itself, for the code that moves the tip.
CChain& GetBestChain();

// Creates the tree node of a stored block and links it to its parent,
// which must be known unless the header has a null previous hash. Returns
// the existing node when the hash is already in the tree and null when the
// parent is missing.
CBlockIndex* AddBlockIndex(const CBlockHeader& header, const uint256& hash,
                           int file, uint32 pos);

// Blocks that broke a rule while being connected are remembered until
// shutdown so that their branch is not tried again.
void MarkBlockInvalid(const uint256& hash);
bool IsBlockMarkedInvalid(const uint256& hash);

// Number of nodes in the block tree.
unsigned int BlockIndexCount();

// Every node of the block tree, in no particular order.
void GetAllBlockIndexes(std::vector<CBlockIndex*>& out);

// inline merkle branch build
#endif
