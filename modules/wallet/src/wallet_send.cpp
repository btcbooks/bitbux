#include "wallet_send.h"

#include "chain_mempool.h"
#include "chain_state.h"
#include "core_amount.h"
#include "tx_builder.h"
#include "tx_fee.h"
#include "util_log.h"
#include "util_time.h"
#include "wallet_coin_select.h"
#include "wallet_wallet.h"

namespace {

// Stores the message for the caller, journals it and passes the code on.
int SendFailure(int code, std::string* error, const std::string& text) {
    if (error != NULL) {
        *error = text;
    }
    LogError("purse: payment not sent: %s", text.c_str());
    return code;
}

}

int64 GetPurseFee(unsigned int bytes, int64 feePerKb) {
    int64 fee = GetFeeForSize(bytes, feePerKb);
    int64 relayFee = GetMinRelayFee(bytes);
    return fee > relayFee ? fee : relayFee;
}

int64 GetPurseFeeRate(int64 feePerKb) {
    return feePerKb > MIN_RELAY_FEE_PER_KB ? feePerKb : MIN_RELAY_FEE_PER_KB;
}

const char* WalletErrorText(int code) {
    switch (code) {
    case WALLET_OK:
        return "no error";
    case WALLET_ERR_AMOUNT:
        return "the amount is not valid";
    case WALLET_ERR_FUNDS:
        return "the purse does not hold enough spendable money";
    case WALLET_ERR_LOCKED:
        return "the purse is locked";
    case WALLET_ERR_SIGN:
        return "the transaction could not be signed";
    case WALLET_ERR_REJECTED:
        return "the transaction was rejected by the ledger rules";
    case WALLET_ERR_STORAGE:
        return "the purse file could not be used";
    case WALLET_ERR_PASSPHRASE:
        return "the passphrase is wrong";
    default:
        return "unknown purse error";
    }
}

int CWallet::SendMoney(const uint160& dest, int64 amount, uint256* txid, std::string* error) {
    // The ledger lock comes first: the pool reports the new transaction
    // back to the purse while it is held.
    CScopedLock chainLock(g_chainLock);
    CScopedLock lock(m_walletLock);
    if (txid != NULL) {
        txid->SetNull();
    }
    if (!m_loaded) {
        return SendFailure(WALLET_ERR_STORAGE, error, "the purse is not loaded");
    }
    if (amount <= 0 || !MoneyRange(amount)) {
        return SendFailure(WALLET_ERR_AMOUNT, error, "the amount must be positive and in range");
    }
    CheckRelock();
    if (IsLocked()) {
        return SendFailure(WALLET_ERR_LOCKED, error, "the purse is locked");
    }

    std::vector<CWalletCoin> coins;
    CollectSpendable(coins, ChainHeight());

    // The change of every attempt goes to the same fresh key, created
    // only once the purse is known to hold enough for the payment.
    bool haveChangeKey = false;
    uint160 changeId;

    CTransaction tx;
    int64 paidFee = 0;
    bool built = false;
    int64 fee = GetPurseFee(EstimateTxSize(1, WALLET_SEND_OUTPUTS), m_feePerKb);
    for (int round = 0; round < WALLET_SEND_MAX_ROUNDS && !built; round++) {
        if (!MoneyRange(amount + fee)) {
            return SendFailure(WALLET_ERR_AMOUNT, error, "amount and fee leave the money range");
        }
        std::vector<CWalletCoin> selected;
        int64 total = 0;
        if (!SelectCoins(coins, amount + fee, selected, &total)) {
            return SendFailure(WALLET_ERR_FUNDS, error,
                               "not enough spendable money for " + FormatMoney(amount) +
                               " and a fee of " + FormatMoney(fee));
        }

        // More inputs make a larger transaction; make sure the selection
        // also pays for itself before anything is signed.
        int64 estimate = GetPurseFee(
            EstimateTxSize((unsigned int)selected.size(), WALLET_SEND_OUTPUTS), m_feePerKb);
        if (estimate > fee) {
            fee = estimate;
            continue;
        }

        if (!haveChangeKey) {
            CPubKey changeKey;
            if (!GetNewKey("", changeKey)) {
                return SendFailure(WALLET_ERR_STORAGE, error,
                                   "no key for the change could be created");
            }
            changeId = changeKey.GetId();
            haveChangeKey = true;
        }

        CTxBuilder builder;
        builder.SetFeePerKb(GetPurseFeeRate(m_feePerKb));
        bool inputsKnown = true;
        for (size_t i = 0; i < selected.size(); i++) {
            const COutPoint& outpoint = selected[i].m_outpoint;
            std::map<uint256, CWalletTx>::const_iterator it = m_txs.find(outpoint.m_hash);
            if (it == m_txs.end() || outpoint.m_n >= it->second.m_tx.m_vout.size()) {
                inputsKnown = false;
                break;
            }
            builder.AddInput(outpoint, it->second.m_tx.m_vout[outpoint.m_n].m_scriptPubKey,
                             selected[i].m_value);
        }
        if (!inputsKnown) {
            return SendFailure(WALLET_ERR_STORAGE, error,
                               "a selected coin vanished from the purse");
        }
        builder.AddOutput(dest, amount);
        builder.SetChange(changeId);

        std::string reason;
        if (!builder.Build(*this, tx, &paidFee, &reason)) {
            return SendFailure(WALLET_ERR_SIGN, error,
                               "the transaction could not be built: " + reason);
        }

        // The size is known only now. When the fee paid falls short of
        // what that size costs, start over asking for the higher fee.
        int64 needed = GetPurseFee(tx.GetSerializeSize(), m_feePerKb);
        if (paidFee >= needed) {
            built = true;
        } else if (needed > fee) {
            fee = needed;
        } else {
            fee += GetPurseFee(FEE_UNIT_BYTES, m_feePerKb);
        }
    }
    if (!built) {
        return SendFailure(WALLET_ERR_SIGN, error,
                           "the fee did not settle, the payment was given up");
    }

    std::string reason;
    if (!AcceptToMemoryPool(tx, NULL, &reason)) {
        return SendFailure(WALLET_ERR_REJECTED, error, reason.empty() ? "rejected" : reason);
    }

    // A registered purse has already heard of the transaction from the
    // pool; one that is not registered records it here.
    uint256 hash = tx.GetHash();
    std::map<uint256, CWalletTx>::iterator it = m_txs.find(hash);
    if (it == m_txs.end()) {
        if (!AddToPurse(tx, WALLET_TX_UNCONFIRMED, GetTime())) {
            LogPrintf("purse: payment %s was sent but could not be recorded",
                      hash.GetHex().c_str());
        }
        it = m_txs.find(hash);
    }
    if (it != m_txs.end() && !it->second.m_fromMe) {
        it->second.m_fromMe = true;
        PersistTx(it->second);
    }

    if (txid != NULL) {
        *txid = hash;
    }
    LogPrintf("purse: sent %s with a fee of %s in transaction %s", FormatMoney(amount).c_str(),
              FormatMoney(paidFee).c_str(), hash.GetHex().c_str());
    return WALLET_OK;
}
// tidy addr relay
// fix txmempool trim
// optimize wallet key encryption on shutdown
// consolidate Base58Check round trip on 32-bit builds
// relax orphan block handling
// optimize addr relay in the p2p layer
