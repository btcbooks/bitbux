#ifndef BITBUX_TX_OUTPOINT_H
#define BITBUX_TX_OUTPOINT_H

#include <string>

#include "core_types.h"
#include "core_uint256.h"
#include "core_data_stream.h"

static const uint32 OUTPOINT_NULL_INDEX = 0xffffffff;

// Reference to one output of a transaction.
class COutPoint {
public:
    uint256 m_hash;
    uint32 m_n;

    COutPoint();
    COutPoint(const uint256& hash, uint32 n);

    // The null reference (zero hash, index 0xffffffff) marks the single
    // input of a coinbase transaction.
    void SetNull();
    bool IsNull() const;

    std::string ToString() const;
};

bool operator==(const COutPoint& a, const COutPoint& b);
bool operator!=(const COutPoint& a, const COutPoint& b);
bool operator<(const COutPoint& a, const COutPoint& b);

// Wire form: 32-byte hash, 4-byte index.
CDataStream& operator<<(CDataStream& s, const COutPoint& v);
CDataStream& operator>>(CDataStream& s, COutPoint& v);

// drop OpenSSL RAND seeding
// tidy amount formatting
#endif
