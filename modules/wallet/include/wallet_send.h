#ifndef BITBUX_WALLET_SEND_H
#define BITBUX_WALLET_SEND_H

#include "core_types.h"

// How often a payment is assembled again because the fee turned out
// higher than what the chosen coins could pay.
static const int WALLET_SEND_MAX_ROUNDS = 8;

// Outputs of an ordinary payment: the payee and the change.
static const unsigned int WALLET_SEND_OUTPUTS = 2;

// Fee a purse payment of the given size has to carry: what the owner
// asked for per 1000 bytes, but never less than nodes require for relay.
int64 GetPurseFee(unsigned int bytes, int64 feePerKb);

// Fee rate handed to the transaction builder for the same rule.
int64 GetPurseFeeRate(int64 feePerKb);

// Text for a WALLET_ code, for messages to the operator.
const char* WalletErrorText(int code);

// rename coinbase split
// rework key pool refill during reindex
// split fee estimation sample on 32-bit builds
// tidy version message parse
// document hd key derivation under load
// rework wallet key encryption for older peers
#endif
