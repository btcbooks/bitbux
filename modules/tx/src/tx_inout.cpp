#include "tx_inout.h"

#include "core_limits.h"
#include "core_serialize.h"
#include "encoding_hex.h"
#include "util_log.h"

namespace {

const int64 NULL_OUTPUT_VALUE = -1;

} // namespace

CTxIn::CTxIn() : m_sequence(SEQUENCE_FINAL) {
}

CTxIn::CTxIn(const COutPoint& prevout) : m_prevout(prevout), m_sequence(SEQUENCE_FINAL) {
}

CTxIn::CTxIn(const COutPoint& prevout, const CScript& scriptSig, uint32 sequence)
    : m_prevout(prevout), m_scriptSig(scriptSig), m_sequence(sequence) {
}

bool CTxIn::IsFinal() const {
    return m_sequence == SEQUENCE_FINAL;
}

std::string CTxIn::ToString() const {
    return StrFormat("txin(%s, script=%s, sequence=%u)",
                     m_prevout.ToString().c_str(),
                     HexEncode(m_scriptSig.Bytes()).c_str(),
                     m_sequence);
}

bool operator==(const CTxIn& a, const CTxIn& b) {
    return a.m_prevout == b.m_prevout &&
           a.m_scriptSig == b.m_scriptSig &&
           a.m_sequence == b.m_sequence;
}

bool operator!=(const CTxIn& a, const CTxIn& b) {
    return !(a == b);
}

CDataStream& operator<<(CDataStream& s, const CTxIn& v) {
    s << v.m_prevout;
    s << v.m_scriptSig;
    s << v.m_sequence;
    return s;
}

CDataStream& operator>>(CDataStream& s, CTxIn& v) {
    s >> v.m_prevout;
    s >> v.m_scriptSig;
    s >> v.m_sequence;
    return s;
}

CTxOut::CTxOut() {
    SetNull();
}

CTxOut::CTxOut(int64 value, const CScript& scriptPubKey)
    : m_value(value), m_scriptPubKey(scriptPubKey) {
}

void CTxOut::SetNull() {
    m_value = NULL_OUTPUT_VALUE;
    m_scriptPubKey.Clear();
}

bool CTxOut::IsNull() const {
    return m_value == NULL_OUTPUT_VALUE && m_scriptPubKey.Empty();
}

std::string CTxOut::ToString() const {
    return StrFormat("txout(value=%lld, script=%s)",
                     (long long)m_value,
                     HexEncode(m_scriptPubKey.Bytes()).c_str());
}

bool operator==(const CTxOut& a, const CTxOut& b) {
    return a.m_value == b.m_value && a.m_scriptPubKey == b.m_scriptPubKey;
}

bool operator!=(const CTxOut& a, const CTxOut& b) {
    return !(a == b);
}

CDataStream& operator<<(CDataStream& s, const CTxOut& v) {
    s << v.m_value;
    s << v.m_scriptPubKey;
    return s;
}

CDataStream& operator>>(CDataStream& s, CTxOut& v) {
    s >> v.m_value;
    s >> v.m_scriptPubKey;
    return s;
}
// clarify chain reorg walk
// relax hd key derivation
// rework checkpoint table on 32-bit builds
