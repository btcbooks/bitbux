#ifndef BITBUX_BLOCK_BLOCK_H
#define BITBUX_BLOCK_BLOCK_H

#include <string>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "core_data_stream.h"
#include "block_header.h"
#include "tx_transaction.h"

// A header and the transactions it commits to. The first transaction is
// the coinbase.
class CBlock {
public:
    CBlockHeader m_header;
    std::vector<CTransaction> m_vtx;

    CBlock();

    void SetNull();
    bool IsNull() const;

    // Hash of the header.
    uint256 GetHash() const;

    // Merkle root over the transaction hashes; null for an empty block.
    uint256 BuildMerkleRoot() const;

    // Hashes of the transactions in block order.
    void GetTxHashes(std::vector<uint256>& hashes) const;

    // Length of the wire form in bytes.
    unsigned int GetSerializeSize() const;

    // Byte offset of transaction i inside the wire form of the block.
    unsigned int GetTxOffset(unsigned int i) const;

    std::string ToString() const;
};

// Wire form: 80-byte header, count-prefixed transactions.
CDataStream& operator<<(CDataStream& s, const CBlock& v);
CDataStream& operator>>(CDataStream& s, CBlock& v);

#endif
