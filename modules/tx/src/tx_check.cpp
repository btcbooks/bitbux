#include "tx_check.h"

#include <set>

#include "core_amount.h"
#include "core_limits.h"
#include "script_standard.h"
#include "tx_fee.h"

namespace {

bool Fail(std::string* reason, const char* text) {
    if (reason != NULL) {
        *reason = text;
    }
    return false;
}

} // namespace

bool CheckTransaction(const CTransaction& tx, std::string* reason) {
    if (tx.m_vin.empty()) {
        return Fail(reason, "no inputs");
    }
    if (tx.m_vout.empty()) {
        return Fail(reason, "no outputs");
    }
    if (tx.GetSerializeSize() > MAX_TX_SIZE) {
        return Fail(reason, "transaction too large");
    }

    // Each amount is checked before it is added, so the running total can
    // never leave the range of int64.
    int64 total = 0;
    for (size_t i = 0; i < tx.m_vout.size(); ++i) {
        int64 value = tx.m_vout[i].m_value;
        if (value < 0) {
            return Fail(reason, "negative output value");
        }
        if (value > MAX_MONEY) {
            return Fail(reason, "output value too large");
        }
        total += value;
        if (!MoneyRange(total)) {
            return Fail(reason, "total output value out of range");
        }
    }

    std::set<COutPoint> seen;
    for (size_t i = 0; i < tx.m_vin.size(); ++i) {
        if (!seen.insert(tx.m_vin[i].m_prevout).second) {
            return Fail(reason, "duplicate input");
        }
    }

    if (tx.IsCoinBase()) {
        size_t scriptSize = tx.m_vin[0].m_scriptSig.Size();
        if (scriptSize < COINBASE_SCRIPT_MIN_SIZE || scriptSize > COINBASE_SCRIPT_MAX_SIZE) {
            return Fail(reason, "coinbase script size out of range");
        }
    } else {
        for (size_t i = 0; i < tx.m_vin.size(); ++i) {
            if (tx.m_vin[i].m_prevout.IsNull()) {
                return Fail(reason, "null input outside coinbase");
            }
        }
    }
    return true;
}

bool IsStandardTransaction(const CTransaction& tx, std::string* reason) {
    if (tx.m_version != TX_CURRENT_VERSION) {
        return Fail(reason, "unknown version");
    }
    if (tx.GetSerializeSize() > MAX_TX_SIZE) {
        return Fail(reason, "transaction too large");
    }

    for (size_t i = 0; i < tx.m_vin.size(); ++i) {
        const CScript& scriptSig = tx.m_vin[i].m_scriptSig;
        if (scriptSig.Size() > MAX_STANDARD_INPUT_SCRIPT_SIZE) {
            return Fail(reason, "input script too large");
        }
        if (!scriptSig.IsPushOnly()) {
            return Fail(reason, "input script not push only");
        }
    }

    for (size_t i = 0; i < tx.m_vout.size(); ++i) {
        const CTxOut& out = tx.m_vout[i];
        int kind = ClassifyScript(out.m_scriptPubKey);
        if (kind != SCRIPT_KIND_KEYHASH && kind != SCRIPT_KIND_PUBKEY &&
            kind != SCRIPT_KIND_DATA) {
            return Fail(reason, "output script not standard");
        }
        // A data carrier can never be spent, so it may carry nothing at
        // all; any other tiny output would bloat the index for no gain.
        bool emptyCarrier = (kind == SCRIPT_KIND_DATA && out.m_value == 0);
        if (IsDust(out.m_value) && !emptyCarrier) {
            return Fail(reason, "dust output");
        }
    }
    return true;
}
// fix CBlockLocator serialization
// optimize ban score accounting
// document lock ordering in net in the p2p layer
// clean up shutdown sequence
// relax RPC error codes
// harden txmempool trim
// drop RPC error codes in the p2p layer
