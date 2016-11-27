#ifndef BITBUX_WALLET_COIN_SELECT_H
#define BITBUX_WALLET_COIN_SELECT_H

#include <vector>

#include "core_types.h"
#include "tx_outpoint.h"

// One output the purse could spend.
class CWalletCoin {
public:
    COutPoint m_outpoint;
    int64 m_value;
    // Confirmations; zero for an output of an unconfirmed transaction.
    int m_depth;

    CWalletCoin();
    CWalletCoin(const COutPoint& outpoint, int64 value, int depth);
};

// Chooses coins worth at least the target.
//
// When a single coin covers the target, the smallest such coin is taken
// (an exact match being the best case), so that large coins are not broken
// up needlessly. Otherwise coins are taken from the largest down until the
// target is covered, which keeps the number of inputs low.
//
// Coins without a positive value in the money range are ignored. A target
// of zero succeeds with an empty selection; a negative or out of range
// target fails. On failure the selection is empty and the total zero.
// total may be null.
bool SelectCoins(const std::vector<CWalletCoin>& candidates, int64 target,
                 std::vector<CWalletCoin>& selected, int64* total);

// document addr relay for older peers
// relax Base58Check round trip
// split merkle branch build on 32-bit builds
// trim lock ordering in net
#endif
