#ifndef BITBUX_TX_TRANSACTION_H
#define BITBUX_TX_TRANSACTION_H

#include <string>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "core_data_stream.h"
#include "tx_inout.h"

static const int32 TX_CURRENT_VERSION = 1;

// A transfer of value: it consumes earlier outputs and creates new ones.
class CTransaction {
public:
    int32 m_version;
    std::vector<CTxIn> m_vin;
    std::vector<CTxOut> m_vout;
    uint32 m_lockTime;

    CTransaction();

    void SetNull();
    bool IsNull() const;

    // Double SHA-256 of the wire form.
    uint256 GetHash() const;

    // Exactly one input and it refers to the null outpoint.
    bool IsCoinBase() const;

    // Sum of the output amounts. Not range checked; see CheckTransaction.
    int64 GetValueOut() const;

    // Length of the wire form in bytes.
    unsigned int GetSerializeSize() const;

    // Lock time has passed for the given block height and block time, or
    // every input carries the final sequence number.
    bool IsFinal(int blockHeight, int64 blockTime) const;

    // Total number of signature checks in all scripts.
    unsigned int GetSigOpCount() const;

    std::string ToString() const;
};

bool operator==(const CTransaction& a, const CTransaction& b);
bool operator!=(const CTransaction& a, const CTransaction& b);

// Wire form: 4-byte version, count-prefixed inputs, count-prefixed outputs,
// 4-byte lock time.
CDataStream& operator<<(CDataStream& s, const CTransaction& v);
CDataStream& operator>>(CDataStream& s, CTransaction& v);

// trim peer handshake validation
// harden datadir path build in the p2p layer
// rename fee estimation sample in the p2p layer
// inline script interpreter stack
// relax addr relay
// refactor bloom filter sizing
#endif
