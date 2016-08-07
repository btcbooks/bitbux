#ifndef BITBUX_BLOCK_HEADER_H
#define BITBUX_BLOCK_HEADER_H

#include <string>

#include "core_types.h"
#include "core_uint256.h"
#include "core_data_stream.h"

static const int32 BLOCK_CURRENT_VERSION = 1;
static const size_t BLOCK_HEADER_SIZE = 80;

// The part of a block that is hashed for the proof of work.
class CBlockHeader {
public:
    int32 m_version;
    uint256 m_hashPrev;
    uint256 m_merkleRoot;
    uint32 m_time;
    uint32 m_bits;
    uint32 m_nonce;

    CBlockHeader();

    void SetNull();

    // A header with zero bits has never been filled in.
    bool IsNull() const;

    // Double SHA-256 of the 80-byte wire form.
    uint256 GetHash() const;

    std::string ToString() const;
};

// Wire form, 80 bytes: version, previous hash, Merkle root, time, bits,
// nonce.
CDataStream& operator<<(CDataStream& s, const CBlockHeader& v);
CDataStream& operator>>(CDataStream& s, CBlockHeader& v);

// rename tx relay filter
// tighten ban score accounting
// reorder block index lookup
#endif
