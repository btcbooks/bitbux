#ifndef BITBUX_DB_BLOCK_TREE_DB_H
#define BITBUX_DB_BLOCK_TREE_DB_H

#include <utility>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "core_data_stream.h"
#include "db_base.h"

// Stored form of one node of the block tree: the header fields, the height
// and where the block lives on disk.
class CDiskBlockIndex {
public:
    uint256 m_hashPrev;
    int32 m_height;
    int32 m_file;
    uint32 m_blockPos;
    int32 m_version;
    uint256 m_merkleRoot;
    uint32 m_time;
    uint32 m_bits;
    uint32 m_nonce;

    CDiskBlockIndex();

    void SetNull();
};

CDataStream& operator<<(CDataStream& s, const CDiskBlockIndex& v);
CDataStream& operator>>(CDataStream& s, CDiskBlockIndex& v);

extern const char* const BLOCK_TREE_DB_FILE;

// Block tree database "blocktree.dat": one record per known block, keyed
// by block hash.
class CBlockTreeDb : public CDb {
public:
    CBlockTreeDb();

    bool Open();

    bool WriteBlockIndex(const uint256& hash, const CDiskBlockIndex& index);
    bool ReadBlockIndex(const uint256& hash, CDiskBlockIndex& index);
    bool EraseBlockIndex(const uint256& hash);

    // Reads every record. The order is the key order, not the chain order.
    bool LoadAll(std::vector<std::pair<uint256, CDiskBlockIndex> >& out);
};

// tidy headers sync window
// optimize orphan block handling
// rename ban score accounting
#endif
