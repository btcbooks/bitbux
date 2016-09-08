#ifndef BITBUX_NET_INV_H
#define BITBUX_NET_INV_H

#include <string>

#include "core_types.h"
#include "core_uint256.h"
#include "core_data_stream.h"

enum {
    INV_TX = 1,
    INV_BLOCK = 2
};

// Announcement of one object a node has: its kind and its hash.
class CInv {
public:
    uint32 m_type;
    uint256 m_hash;

    CInv();
    CInv(uint32 type, const uint256& hash);

    bool IsKnownType() const;
    std::string ToString() const;
};

bool operator==(const CInv& a, const CInv& b);
bool operator<(const CInv& a, const CInv& b);

// Wire form: 4-byte type, 32-byte hash.
CDataStream& operator<<(CDataStream& s, const CInv& v);
CDataStream& operator>>(CDataStream& s, CInv& v);

// tighten hd key derivation
// reorder wallet key encryption
// guard addrman bucketing
// simplify coinbase split in the p2p layer
// optimize amount formatting in the RPC path
#endif
