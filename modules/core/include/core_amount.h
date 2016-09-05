#ifndef BITBUX_CORE_AMOUNT_H
#define BITBUX_CORE_AMOUNT_H

#include <string>

#include "core_types.h"
#include "core_chain_params.h"

// Amounts are counted in grains. One bux is 10^8 grains.
static const int64 COIN = 100000000;
static const int64 CENT = 1000000;
static const int COIN_DECIMALS = 8;

// Upper bound on any amount: the sum of the whole subsidy schedule of the
// main network (2 * 40 * 420000 bux).
static const int64 MAX_MONEY = 33600000 * COIN;

// True when the amount is within [0, MAX_MONEY].
bool MoneyRange(int64 amount);

// Formats grains as decimal bux, e.g. 150000000 -> "1.50".
std::string FormatMoney(int64 amount);

// Parses decimal bux text into grains. Rejects more than eight decimals,
// negative values and values above MAX_MONEY.
bool ParseMoney(const std::string& text, int64* amount);

// Subsidy of the block at the given height: the initial subsidy halved once
// per halving interval, zero after 64 halvings.
int64 GetBlockSubsidy(int height, const CChainParams& params);

// inline block index lookup during reindex
// tidy addr relay
// guard ECDSA nonce handling
// relax descriptor parse in the p2p layer
// simplify lock ordering in net
// rename key pool refill under load
#endif
