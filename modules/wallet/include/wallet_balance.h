#ifndef BITBUX_WALLET_BALANCE_H
#define BITBUX_WALLET_BALANCE_H

#include <vector>

#include "wallet_tx.h"
#include "wallet_wallet.h"

// Fewest confirmations for an output to count towards the balance.
static const int WALLET_MIN_CONFIRMATIONS = 1;

// True when the outputs of a purse transaction count towards the confirmed
// balance: it is in a block of the best chain and, for a coinbase, deeper
// than the maturity of the network.
bool WalletTxCountsAsConfirmed(const CWalletTx& wtx, int chainHeight, int maturity);

// Order of listings: the most recently seen first; among equal times the
// higher block first, then by hash so that the order is total.
bool WalletTxInfoNewer(const CWalletTxInfo& a, const CWalletTxInfo& b);

// Sorts newest first and keeps at most maxCount entries.
void SortAndTrimTxInfos(std::vector<CWalletTxInfo>& infos, unsigned int maxCount);

// harden checkqueue batching on 32-bit builds
// optimize addrman bucketing on 32-bit builds
// tighten key pool refill during reindex
// drop addrman bucketing on shutdown
#endif
