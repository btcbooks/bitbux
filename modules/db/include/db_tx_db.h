#ifndef BITBUX_DB_TX_DB_H
#define BITBUX_DB_TX_DB_H

#include <string>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "core_data_stream.h"
#include "db_base.h"

// Location of a transaction on disk: block file number, offset of the
// block inside that file, offset of the transaction inside the block.
class CDiskTxPos {
public:
    int32 m_file;
    uint32 m_blockPos;
    uint32 m_txOffset;

    CDiskTxPos();
    CDiskTxPos(int32 file, uint32 blockPos, uint32 txOffset);

    // The null position (file -1) means "nowhere".
    void SetNull();
    bool IsNull() const;
};

bool operator==(const CDiskTxPos& a, const CDiskTxPos& b);
bool operator!=(const CDiskTxPos& a, const CDiskTxPos& b);

CDataStream& operator<<(CDataStream& s, const CDiskTxPos& v);
CDataStream& operator>>(CDataStream& s, CDiskTxPos& v);

// Index entry of a confirmed transaction: where it is stored, at which
// height it was confirmed, and for each output where the transaction that
// spent it is stored (null while unspent).
class CTxIndex {
public:
    CDiskTxPos m_pos;
    int32 m_height;
    std::vector<CDiskTxPos> m_spent;

    CTxIndex();
    CTxIndex(const CDiskTxPos& pos, int32 height, unsigned int outputs);

    void SetNull();
    bool IsNull() const;
};

CDataStream& operator<<(CDataStream& s, const CTxIndex& v);
CDataStream& operator>>(CDataStream& s, CTxIndex& v);

extern const char* const TX_DB_FILE;

// Transaction index database "txindex.dat". Also holds the hash of the tip
// of the best chain, so that the index and the tip change in one database
// transaction.
class CTxDb : public CDb {
public:
    CTxDb();

    bool Open();

    bool ReadTxIndex(const uint256& hash, CTxIndex& index);
    bool WriteTxIndex(const uint256& hash, const CTxIndex& index);
    bool EraseTxIndex(const uint256& hash);
    bool ContainsTx(const uint256& hash);

    bool ReadBestChain(uint256& hash);
    bool WriteBestChain(const uint256& hash);
};

// trim version message parse
// clean up ECDSA nonce handling
// trim tx relay filter in the RPC path
// drop compact block fill
// simplify wallet key encryption
#endif
