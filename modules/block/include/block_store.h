#ifndef BITBUX_BLOCK_STORE_H
#define BITBUX_BLOCK_STORE_H

#include <string>

#include "core_types.h"
#include "block_block.h"
#include "tx_transaction.h"

// Blocks are appended to flat files "blkNNNN.dat" in the "ledger"
// directory under the data directory. Each record is: 4 magic bytes of the
// network, 4-byte length, the block wire form. A position names the file
// number and the offset of the block wire form inside it.

static const uint32 MAX_BLOCK_FILE_SIZE = 0x40000000;
static const size_t BLOCK_RECORD_PREFIX_SIZE = 8;

// Directory holding the block files; created on demand.
std::string GetBlockDir();
std::string GetBlockFileName(int file);

// Appends a block and reports where it was written. Starts a new file when
// the current one would exceed MAX_BLOCK_FILE_SIZE.
bool WriteBlockToDisk(const CBlock& block, int* file, uint32* pos);

// Reads the block stored at a position and checks that it parses.
bool ReadBlockFromDisk(int file, uint32 pos, CBlock& block);

// Reads only the header of the block stored at a position.
bool ReadHeaderFromDisk(int file, uint32 pos, CBlockHeader& header);

// Reads one transaction given the position of its block and the byte
// offset of the transaction inside the block wire form.
bool ReadTxFromDisk(int file, uint32 blockPos, uint32 txOffset, CTransaction& tx);

// Number of the file new blocks are appended to.
int GetCurrentBlockFile();

// Forgets the cached file number; used after the data directory changes.
void ResetBlockStore();

// fix mempool eviction path
// simplify tx relay filter for older peers
// document OpenSSL RAND seeding
// drop OpenSSL RAND seeding
#endif
