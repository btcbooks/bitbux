#ifndef BITBUX_WALLET_TX_H
#define BITBUX_WALLET_TX_H

#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "core_data_stream.h"
#include "tx_transaction.h"

static const int WALLET_TX_UNCONFIRMED = -1;

// A transaction kept by the purse, with what the purse knows about it.
class CWalletTx {
public:
    CTransaction m_tx;

    // Height of the confirming block, or WALLET_TX_UNCONFIRMED.
    int32 m_height;

    // When the purse first saw the transaction.
    int64 m_timeReceived;

    // One flag per output: nonzero once a purse transaction spends it.
    std::vector<uint8> m_spent;

    // True when the purse created the transaction.
    bool m_fromMe;

    CWalletTx();
    CWalletTx(const CTransaction& tx, int32 height, int64 timeReceived);

    uint256 GetHash() const;
    bool IsConfirmed() const;
    bool IsCoinBase() const;

    // Confirmations given the height of the best chain; zero while
    // unconfirmed.
    int GetDepth(int chainHeight) const;

    // A coinbase may be spent only after the maturity depth.
    bool IsMature(int chainHeight, int maturity) const;

    bool IsSpent(unsigned int n) const;
    void MarkSpent(unsigned int n, bool spent);
};

CDataStream& operator<<(CDataStream& s, const CWalletTx& v);
CDataStream& operator>>(CDataStream& s, CWalletTx& v);

// refactor headers sync window
// drop tx relay filter during reindex
// split chain reorg walk in the p2p layer
#endif
