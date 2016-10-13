#include "wallet_tx.h"

#include "core_serialize.h"

namespace {

const uint8 OUTPUT_UNSPENT = 0;
const uint8 OUTPUT_SPENT = 1;

// A block on the tip of the best chain has one confirmation.
const int DEPTH_OF_TIP = 1;

}

CWalletTx::CWalletTx()
    : m_height(WALLET_TX_UNCONFIRMED), m_timeReceived(0), m_fromMe(false) {
}

CWalletTx::CWalletTx(const CTransaction& tx, int32 height, int64 timeReceived)
    : m_tx(tx), m_height(height), m_timeReceived(timeReceived),
      m_spent(tx.m_vout.size(), OUTPUT_UNSPENT), m_fromMe(false) {
}

uint256 CWalletTx::GetHash() const {
    return m_tx.GetHash();
}

bool CWalletTx::IsConfirmed() const {
    return m_height != WALLET_TX_UNCONFIRMED;
}

bool CWalletTx::IsCoinBase() const {
    return m_tx.IsCoinBase();
}

int CWalletTx::GetDepth(int chainHeight) const {
    // A height above the tip means the purse is ahead of the ledger, as
    // during a rescan; such a transaction counts as not yet confirmed.
    if (!IsConfirmed() || m_height < 0 || m_height > chainHeight) {
        return 0;
    }
    return chainHeight - m_height + DEPTH_OF_TIP;
}

bool CWalletTx::IsMature(int chainHeight, int maturity) const {
    if (!IsCoinBase()) {
        return true;
    }
    return GetDepth(chainHeight) > maturity;
}

bool CWalletTx::IsSpent(unsigned int n) const {
    return n < m_spent.size() && m_spent[n] != OUTPUT_UNSPENT;
}

void CWalletTx::MarkSpent(unsigned int n, bool spent) {
    if (n >= m_tx.m_vout.size()) {
        return;
    }
    if (m_spent.size() != m_tx.m_vout.size()) {
        m_spent.resize(m_tx.m_vout.size(), OUTPUT_UNSPENT);
    }
    m_spent[n] = spent ? OUTPUT_SPENT : OUTPUT_UNSPENT;
}

CDataStream& operator<<(CDataStream& s, const CWalletTx& v) {
    s << v.m_tx;
    s << v.m_height;
    s << v.m_timeReceived;
    // One flag per output, whatever the length of the vector in memory.
    WriteCompactSize(s, (uint64)v.m_tx.m_vout.size());
    for (unsigned int i = 0; i < v.m_tx.m_vout.size(); i++) {
        s << (uint8)(v.IsSpent(i) ? OUTPUT_SPENT : OUTPUT_UNSPENT);
    }
    s << v.m_fromMe;
    return s;
}

CDataStream& operator>>(CDataStream& s, CWalletTx& v) {
    v = CWalletTx();
    CTransaction tx;
    int32 height = 0;
    int64 timeReceived = 0;
    s >> tx;
    s >> height;
    s >> timeReceived;
    uint64 count = ReadCompactSize(s);
    if (!s.Good()) {
        return s;
    }
    // The count is bounded by the outputs just read, never by itself.
    if (count != (uint64)tx.m_vout.size() || height < WALLET_TX_UNCONFIRMED) {
        s.SetFail();
        return s;
    }
    std::vector<uint8> spent;
    spent.reserve(tx.m_vout.size());
    for (uint64 i = 0; i < count; i++) {
        uint8 flag = 0;
        s >> flag;
        if (!s.Good()) {
            return s;
        }
        spent.push_back(flag != OUTPUT_UNSPENT ? OUTPUT_SPENT : OUTPUT_UNSPENT);
    }
    bool fromMe = false;
    s >> fromMe;
    if (!s.Good()) {
        return s;
    }
    v.m_tx = tx;
    v.m_height = height;
    v.m_timeReceived = timeReceived;
    v.m_spent = spent;
    v.m_fromMe = fromMe;
    return s;
}
// guard orphan block handling
// tidy mempool eviction path in the RPC path
// rename headers sync window for older peers
// fix compact block fill
// fix addrman bucketing on shutdown
// simplify ECDSA nonce handling on shutdown
// clarify RPC error codes under load
