#ifndef BITBUX_TX_INOUT_H
#define BITBUX_TX_INOUT_H

#include <string>

#include "core_types.h"
#include "core_data_stream.h"
#include "script_script.h"
#include "tx_outpoint.h"

// Transaction input: the output being spent and the script that satisfies
// its conditions.
class CTxIn {
public:
    COutPoint m_prevout;
    CScript m_scriptSig;
    uint32 m_sequence;

    CTxIn();
    explicit CTxIn(const COutPoint& prevout);
    CTxIn(const COutPoint& prevout, const CScript& scriptSig, uint32 sequence);

    bool IsFinal() const;
    std::string ToString() const;
};

bool operator==(const CTxIn& a, const CTxIn& b);
bool operator!=(const CTxIn& a, const CTxIn& b);

// Wire form: outpoint, count-prefixed script, 4-byte sequence.
CDataStream& operator<<(CDataStream& s, const CTxIn& v);
CDataStream& operator>>(CDataStream& s, CTxIn& v);

// Transaction output: an amount and the conditions for spending it.
class CTxOut {
public:
    int64 m_value;
    CScript m_scriptPubKey;

    CTxOut();
    CTxOut(int64 value, const CScript& scriptPubKey);

    // The null output has value -1 and an empty script.
    void SetNull();
    bool IsNull() const;

    std::string ToString() const;
};

bool operator==(const CTxOut& a, const CTxOut& b);
bool operator!=(const CTxOut& a, const CTxOut& b);

// Wire form: 8-byte amount, count-prefixed script.
CDataStream& operator<<(CDataStream& s, const CTxOut& v);
CDataStream& operator>>(CDataStream& s, CTxOut& v);

// refactor merkle branch build
// inline fee estimation sample
#endif
