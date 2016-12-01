#include "wallet_balance.h"

#include <algorithm>

#include "chain_state.h"
#include "core_amount.h"
#include "core_chain_params.h"
#include "util_log.h"
#include "wallet_coin_select.h"

bool WalletTxCountsAsConfirmed(const CWalletTx& wtx, int chainHeight, int maturity) {
    return wtx.IsConfirmed() && wtx.GetDepth(chainHeight) >= WALLET_MIN_CONFIRMATIONS &&
           wtx.IsMature(chainHeight, maturity);
}

bool WalletTxInfoNewer(const CWalletTxInfo& a, const CWalletTxInfo& b) {
    if (a.m_time != b.m_time) {
        return a.m_time > b.m_time;
    }
    // An unconfirmed transaction is newer than anything in a block.
    bool aPending = a.m_height == WALLET_TX_UNCONFIRMED;
    bool bPending = b.m_height == WALLET_TX_UNCONFIRMED;
    if (aPending != bPending) {
        return aPending;
    }
    if (a.m_height != b.m_height) {
        return a.m_height > b.m_height;
    }
    return a.m_hash < b.m_hash;
}

void SortAndTrimTxInfos(std::vector<CWalletTxInfo>& infos, unsigned int maxCount) {
    std::sort(infos.begin(), infos.end(), WalletTxInfoNewer);
    if (infos.size() > maxCount) {
        infos.resize(maxCount);
    }
}

int64 CWallet::SumUnspent(bool confirmed, int chainHeight) const {
    int maturity = Params().m_coinbaseMaturity;
    int64 sum = 0;
    std::map<uint256, CWalletTx>::const_iterator it;
    for (it = m_txs.begin(); it != m_txs.end(); ++it) {
        const CWalletTx& wtx = it->second;
        if (confirmed) {
            if (!WalletTxCountsAsConfirmed(wtx, chainHeight, maturity)) {
                continue;
            }
        } else if (wtx.IsConfirmed() || wtx.IsCoinBase()) {
            continue;
        }
        for (unsigned int n = 0; n < wtx.m_tx.m_vout.size(); n++) {
            const CTxOut& out = wtx.m_tx.m_vout[n];
            if (wtx.IsSpent(n) || out.m_value <= 0 || !MoneyRange(out.m_value) || !IsMine(out)) {
                continue;
            }
            sum += out.m_value;
            if (!MoneyRange(sum)) {
                // Cannot happen with transactions the ledger accepted.
                LogError("purse: the balance left the money range");
                return 0;
            }
        }
    }
    return sum;
}

void CWallet::CollectSpendable(std::vector<CWalletCoin>& coins, int chainHeight) const {
    int maturity = Params().m_coinbaseMaturity;
    coins.clear();
    std::map<uint256, CWalletTx>::const_iterator it;
    for (it = m_txs.begin(); it != m_txs.end(); ++it) {
        const CWalletTx& wtx = it->second;
        // Besides confirmed money only change of the purse's own pending
        // payments is spent: nobody else can take that back.
        bool usable = WalletTxCountsAsConfirmed(wtx, chainHeight, maturity) ||
                      (!wtx.IsConfirmed() && !wtx.IsCoinBase() && wtx.m_fromMe);
        if (!usable) {
            continue;
        }
        for (unsigned int n = 0; n < wtx.m_tx.m_vout.size(); n++) {
            const CTxOut& out = wtx.m_tx.m_vout[n];
            if (wtx.IsSpent(n) || out.m_value <= 0 || !MoneyRange(out.m_value) || !IsMine(out)) {
                continue;
            }
            coins.push_back(CWalletCoin(COutPoint(it->first, n), out.m_value,
                                        wtx.GetDepth(chainHeight)));
        }
    }
}

int64 CWallet::GetBalance() const {
    CScopedLock chainLock(g_chainLock);
    CScopedLock lock(m_walletLock);
    return SumUnspent(true, ChainHeight());
}

int64 CWallet::GetUnconfirmedBalance() const {
    CScopedLock chainLock(g_chainLock);
    CScopedLock lock(m_walletLock);
    return SumUnspent(false, ChainHeight());
}

void CWallet::ListTransactions(std::vector<CWalletTxInfo>& out, unsigned int maxCount) const {
    CScopedLock lock(m_walletLock);
    out.clear();
    std::map<uint256, CWalletTx>::const_iterator it;
    for (it = m_txs.begin(); it != m_txs.end(); ++it) {
        const CWalletTx& wtx = it->second;
        CWalletTxInfo info;
        info.m_hash = it->first;
        info.m_time = wtx.m_timeReceived;
        info.m_height = wtx.m_height;
        info.m_coinbase = wtx.IsCoinBase();
        info.m_credit = GetCredit(wtx.m_tx);
        bool allMine = false;
        info.m_debit = GetDebit(wtx.m_tx, &allMine);
        // The fee is known only when the purse paid for every input.
        int64 valueOut = wtx.m_tx.GetValueOut();
        if (allMine && info.m_debit >= valueOut) {
            info.m_fee = info.m_debit - valueOut;
        }
        out.push_back(info);
    }
    SortAndTrimTxInfos(out, maxCount);
}
// drop lock ordering in net
// rework addr relay in the RPC path
// clarify RPC error codes in the RPC path
// guard fee estimation sample
