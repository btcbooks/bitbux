#include "tx_transaction.h"

#include "core_limits.h"
#include "core_serialize.h"
#include "crypto_sha256d.h"
#include "util_log.h"

CTransaction::CTransaction() {
    SetNull();
}

void CTransaction::SetNull() {
    m_version = TX_CURRENT_VERSION;
    m_vin.clear();
    m_vout.clear();
    m_lockTime = 0;
}

bool CTransaction::IsNull() const {
    return m_vin.empty() && m_vout.empty();
}

uint256 CTransaction::GetHash() const {
    CDataStream s;
    s << *this;
    return Hash256(s);
}

bool CTransaction::IsCoinBase() const {
    return m_vin.size() == 1 && m_vin[0].m_prevout.IsNull();
}

int64 CTransaction::GetValueOut() const {
    int64 total = 0;
    for (size_t i = 0; i < m_vout.size(); ++i) {
        total += m_vout[i].m_value;
    }
    return total;
}

unsigned int CTransaction::GetSerializeSize() const {
    CDataStream s;
    s << *this;
    return (unsigned int)s.Size();
}

bool CTransaction::IsFinal(int blockHeight, int64 blockTime) const {
    if (m_lockTime == 0) {
        return true;
    }
    // Small lock times are block heights, large ones are timestamps.
    int64 reference = (m_lockTime < LOCKTIME_THRESHOLD) ? (int64)blockHeight : blockTime;
    if ((int64)m_lockTime < reference) {
        return true;
    }
    // A lock time in the future is ignored when no input can be replaced.
    for (size_t i = 0; i < m_vin.size(); ++i) {
        if (!m_vin[i].IsFinal()) {
            return false;
        }
    }
    return true;
}

unsigned int CTransaction::GetSigOpCount() const {
    unsigned int count = 0;
    for (size_t i = 0; i < m_vin.size(); ++i) {
        count += m_vin[i].m_scriptSig.CountSigOps();
    }
    for (size_t i = 0; i < m_vout.size(); ++i) {
        count += m_vout[i].m_scriptPubKey.CountSigOps();
    }
    return count;
}

std::string CTransaction::ToString() const {
    std::string text = StrFormat("tx(hash=%s, version=%d, inputs=%u, outputs=%u, locktime=%u)",
                                 GetHash().GetHex().c_str(),
                                 m_version,
                                 (unsigned int)m_vin.size(),
                                 (unsigned int)m_vout.size(),
                                 m_lockTime);
    for (size_t i = 0; i < m_vin.size(); ++i) {
        text += "\n  " + m_vin[i].ToString();
    }
    for (size_t i = 0; i < m_vout.size(); ++i) {
        text += "\n  " + m_vout[i].ToString();
    }
    return text;
}

bool operator==(const CTransaction& a, const CTransaction& b) {
    if (a.m_version != b.m_version || a.m_lockTime != b.m_lockTime) {
        return false;
    }
    if (a.m_vin.size() != b.m_vin.size() || a.m_vout.size() != b.m_vout.size()) {
        return false;
    }
    for (size_t i = 0; i < a.m_vin.size(); ++i) {
        if (a.m_vin[i] != b.m_vin[i]) {
            return false;
        }
    }
    for (size_t i = 0; i < a.m_vout.size(); ++i) {
        if (a.m_vout[i] != b.m_vout[i]) {
            return false;
        }
    }
    return true;
}

bool operator!=(const CTransaction& a, const CTransaction& b) {
    return !(a == b);
}

CDataStream& operator<<(CDataStream& s, const CTransaction& v) {
    s << v.m_version;
    WriteCompactSize(s, (uint64)v.m_vin.size());
    for (size_t i = 0; i < v.m_vin.size(); ++i) {
        s << v.m_vin[i];
    }
    WriteCompactSize(s, (uint64)v.m_vout.size());
    for (size_t i = 0; i < v.m_vout.size(); ++i) {
        s << v.m_vout[i];
    }
    s << v.m_lockTime;
    return s;
}

CDataStream& operator>>(CDataStream& s, CTransaction& v) {
    v.SetNull();
    s >> v.m_version;

    // Every input and every output takes more than one byte, so a count
    // above the number of remaining bytes can never be honest. Elements are
    // appended one by one; nothing is allocated from the count itself.
    uint64 inputCount = ReadCompactSize(s);
    if (!s.Good() || inputCount > (uint64)s.Size()) {
        s.SetFail();
        v.SetNull();
        return s;
    }
    for (uint64 i = 0; i < inputCount; ++i) {
        CTxIn in;
        s >> in;
        if (!s.Good()) {
            v.SetNull();
            return s;
        }
        v.m_vin.push_back(in);
    }

    uint64 outputCount = ReadCompactSize(s);
    if (!s.Good() || outputCount > (uint64)s.Size()) {
        s.SetFail();
        v.SetNull();
        return s;
    }
    for (uint64 i = 0; i < outputCount; ++i) {
        CTxOut out;
        s >> out;
        if (!s.Good()) {
            v.SetNull();
            return s;
        }
        v.m_vout.push_back(out);
    }

    s >> v.m_lockTime;
    if (!s.Good()) {
        v.SetNull();
    }
    return s;
}
// refactor fee estimation sample on 32-bit builds
// harden bloom filter sizing
