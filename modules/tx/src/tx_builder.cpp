#include "tx_builder.h"

#include "core_amount.h"
#include "script_interpreter.h"
#include "script_standard.h"
#include "tx_check.h"
#include "tx_fee.h"
#include "tx_sign.h"
#include "util_log.h"

namespace {

// The size estimate assumes key hash scripts. When other scripts make the
// signed transaction larger than estimated the fee is raised and the
// transaction rebuilt; the size settles after very few rounds.
const int MAX_BUILD_ROUNDS = 4;

bool Fail(std::string* reason, const std::string& text) {
    if (reason != NULL) {
        *reason = text;
    }
    return false;
}

int64 MaxFee(int64 a, int64 b) {
    return a > b ? a : b;
}

} // namespace

CTxBuilder::CTxBuilder() : m_haveChange(false), m_feePerKb(MIN_FEE_PER_KB) {
}

void CTxBuilder::Clear() {
    m_outpoints.clear();
    m_prevScripts.clear();
    m_inputValues.clear();
    m_outputs.clear();
    m_haveChange = false;
    m_changeKeyId.SetNull();
}

void CTxBuilder::AddInput(const COutPoint& outpoint, const CScript& prevScriptPubKey,
                          int64 value) {
    m_outpoints.push_back(outpoint);
    m_prevScripts.push_back(prevScriptPubKey);
    m_inputValues.push_back(value);
}

void CTxBuilder::AddOutput(const uint160& keyId, int64 value) {
    m_outputs.push_back(CTxOut(value, MakePayToKeyHash(keyId)));
}

void CTxBuilder::AddOutput(const CScript& scriptPubKey, int64 value) {
    m_outputs.push_back(CTxOut(value, scriptPubKey));
}

void CTxBuilder::SetChange(const uint160& keyId) {
    m_changeKeyId = keyId;
    m_haveChange = true;
}

void CTxBuilder::SetFeePerKb(int64 feePerKb) {
    m_feePerKb = feePerKb < 0 ? 0 : feePerKb;
}

int64 CTxBuilder::GetFeePerKb() const {
    return m_feePerKb;
}

unsigned int CTxBuilder::InputCount() const {
    return (unsigned int)m_outpoints.size();
}

unsigned int CTxBuilder::OutputCount() const {
    return (unsigned int)m_outputs.size();
}

int64 CTxBuilder::GetInputTotal() const {
    int64 total = 0;
    for (size_t i = 0; i < m_inputValues.size(); ++i) {
        total += m_inputValues[i];
    }
    return total;
}

int64 CTxBuilder::GetOutputTotal() const {
    int64 total = 0;
    for (size_t i = 0; i < m_outputs.size(); ++i) {
        total += m_outputs[i].m_value;
    }
    return total;
}

bool CTxBuilder::Assemble(const CKeyStore& keystore, int64 requiredFeeWithChange,
                          int64 requiredFeeWithoutChange, CTransaction& tx,
                          int64* paidFee, std::string* reason) const {
    int64 totalIn = GetInputTotal();
    int64 totalOut = GetOutputTotal();

    tx.SetNull();
    for (size_t i = 0; i < m_outpoints.size(); ++i) {
        tx.m_vin.push_back(CTxIn(m_outpoints[i]));
    }
    tx.m_vout = m_outputs;

    int64 change = totalIn - totalOut - requiredFeeWithChange;
    if (change >= DUST_THRESHOLD) {
        // Without a change key the surplus would silently become fee.
        if (!m_haveChange) {
            return Fail(reason, "no change key for the surplus");
        }
        tx.m_vout.push_back(CTxOut(change, MakePayToKeyHash(m_changeKeyId)));
        *paidFee = requiredFeeWithChange;
    } else {
        // Too little is left for an output of its own: the fee takes it.
        if (totalIn - totalOut < requiredFeeWithoutChange) {
            return Fail(reason, "inputs do not cover outputs and fee");
        }
        *paidFee = totalIn - totalOut;
    }

    for (size_t i = 0; i < tx.m_vin.size(); ++i) {
        if (!SignInput(keystore, m_prevScripts[i], tx, (unsigned int)i, SIGHASH_ALL)) {
            return Fail(reason, StrFormat("cannot sign input %u", (unsigned int)i));
        }
    }
    return true;
}

bool CTxBuilder::Build(const CKeyStore& keystore, CTransaction& tx, int64* fee,
                       std::string* reason) const {
    tx.SetNull();
    if (m_outpoints.empty()) {
        return Fail(reason, "no inputs");
    }
    if (m_outputs.empty()) {
        return Fail(reason, "no outputs");
    }

    int64 totalIn = 0;
    for (size_t i = 0; i < m_inputValues.size(); ++i) {
        if (!MoneyRange(m_inputValues[i])) {
            return Fail(reason, "input value out of range");
        }
        totalIn += m_inputValues[i];
        if (!MoneyRange(totalIn)) {
            return Fail(reason, "input total out of range");
        }
    }
    int64 totalOut = 0;
    for (size_t i = 0; i < m_outputs.size(); ++i) {
        const CTxOut& out = m_outputs[i];
        if (!MoneyRange(out.m_value)) {
            return Fail(reason, "output value out of range");
        }
        bool emptyCarrier = (out.m_value == 0 && IsUnspendable(out.m_scriptPubKey));
        if (IsDust(out.m_value) && !emptyCarrier) {
            return Fail(reason, "dust output");
        }
        totalOut += out.m_value;
        if (!MoneyRange(totalOut)) {
            return Fail(reason, "output total out of range");
        }
    }
    if (totalOut > totalIn) {
        return Fail(reason, "inputs do not cover outputs and fee");
    }

    unsigned int inputs = (unsigned int)m_outpoints.size();
    unsigned int outputs = (unsigned int)m_outputs.size();
    int64 feeWithChange = GetFeeForSize(EstimateTxSize(inputs, outputs + 1), m_feePerKb);
    int64 feeWithoutChange = GetFeeForSize(EstimateTxSize(inputs, outputs), m_feePerKb);

    CTransaction candidate;
    int64 paidFee = 0;
    bool settled = false;
    for (int round = 0; round < MAX_BUILD_ROUNDS && !settled; ++round) {
        if (!Assemble(keystore, feeWithChange, feeWithoutChange, candidate, &paidFee, reason)) {
            return false;
        }
        int64 neededFee = GetFeeForSize(candidate.GetSerializeSize(), m_feePerKb);
        if (paidFee >= neededFee) {
            settled = true;
        } else {
            feeWithChange = MaxFee(feeWithChange, neededFee);
            feeWithoutChange = MaxFee(feeWithoutChange, neededFee);
        }
    }
    if (!settled) {
        return Fail(reason, "fee does not settle for the final size");
    }

    for (size_t i = 0; i < candidate.m_vin.size(); ++i) {
        int scriptError = SCRIPT_OK;
        if (!VerifyInput(m_prevScripts[i], candidate, (unsigned int)i, &scriptError)) {
            return Fail(reason, StrFormat("input %u does not verify: %s", (unsigned int)i,
                                          ScriptErrorString(scriptError)));
        }
    }
    std::string checkReason;
    if (!CheckTransaction(candidate, &checkReason)) {
        return Fail(reason, "built transaction is invalid: " + checkReason);
    }

    tx = candidate;
    if (fee != NULL) {
        *fee = paidFee;
    }
    return true;
}
