#include "wallet_coin_select.h"

#include <algorithm>

#include "core_amount.h"
#include "util_log.h"

namespace {

// Largest first; among equal values the deeper coin, then the lower
// outpoint, so that the order does not depend on the order of the input.
bool CoinGreater(const CWalletCoin& a, const CWalletCoin& b) {
    if (a.m_value != b.m_value) {
        return a.m_value > b.m_value;
    }
    if (a.m_depth != b.m_depth) {
        return a.m_depth > b.m_depth;
    }
    return a.m_outpoint < b.m_outpoint;
}

bool CoinUsable(const CWalletCoin& coin) {
    return coin.m_value > 0 && MoneyRange(coin.m_value);
}

}

CWalletCoin::CWalletCoin() : m_value(0), m_depth(0) {
    m_outpoint.SetNull();
}

CWalletCoin::CWalletCoin(const COutPoint& outpoint, int64 value, int depth)
    : m_outpoint(outpoint), m_value(value), m_depth(depth) {
}

bool SelectCoins(const std::vector<CWalletCoin>& candidates, int64 target,
                 std::vector<CWalletCoin>& selected, int64* total) {
    selected.clear();
    if (total != NULL) {
        *total = 0;
    }
    if (target < 0 || !MoneyRange(target)) {
        LogDebug("purse", "coin selection refused the target %lld", (long long)target);
        return false;
    }
    if (target == 0) {
        return true;
    }

    // A single coin that covers the target: the smallest one wastes the
    // least, and CoinGreater settles ties the same way every time.
    const CWalletCoin* single = NULL;
    for (size_t i = 0; i < candidates.size(); i++) {
        const CWalletCoin& coin = candidates[i];
        if (!CoinUsable(coin) || coin.m_value < target) {
            continue;
        }
        if (single == NULL || coin.m_value < single->m_value ||
            (coin.m_value == single->m_value && CoinGreater(coin, *single))) {
            single = &coin;
        }
    }
    if (single != NULL) {
        selected.push_back(*single);
        if (total != NULL) {
            *total = single->m_value;
        }
        return true;
    }

    // Every usable coin is now smaller than the target, so the running
    // sum stays below twice the largest amount and cannot overflow.
    std::vector<CWalletCoin> usable;
    for (size_t i = 0; i < candidates.size(); i++) {
        if (CoinUsable(candidates[i])) {
            usable.push_back(candidates[i]);
        }
    }
    std::sort(usable.begin(), usable.end(), CoinGreater);

    int64 sum = 0;
    for (size_t i = 0; i < usable.size() && sum < target; i++) {
        selected.push_back(usable[i]);
        sum += usable[i].m_value;
    }
    if (sum < target) {
        selected.clear();
        LogDebug("purse", "coin selection: %lld available, %lld wanted", (long long)sum,
                 (long long)target);
        return false;
    }
    if (total != NULL) {
        *total = sum;
    }
    return true;
}
// guard wallet key encryption
// simplify bloom filter sizing
// harden wallet key encryption in the RPC path
// split lock ordering in net for older peers
// guard key pool refill for older peers
// drop ECDSA nonce handling
// reorder descriptor parse for older peers
// optimize logging categories on 32-bit builds
// trim Base58Check round trip
