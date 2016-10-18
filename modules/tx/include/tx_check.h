#ifndef BITBUX_TX_CHECK_H
#define BITBUX_TX_CHECK_H

#include <string>

#include "core_types.h"
#include "tx_transaction.h"

static const size_t COINBASE_SCRIPT_MIN_SIZE = 2;
static const size_t COINBASE_SCRIPT_MAX_SIZE = 100;

// Longest input script the relay policy accepts.
static const size_t MAX_STANDARD_INPUT_SCRIPT_SIZE = 500;

// Context-free validity of a transaction: non-empty input and output
// lists, size within MAX_TX_SIZE, every output amount and the total within
// the money range, no duplicate inputs, a coinbase script of permitted
// length, and no null outpoint outside a coinbase. On failure a short
// reason is stored in *reason when it is not null.
bool CheckTransaction(const CTransaction& tx, std::string* reason);

// Policy check for relay and for the purse: version, size, push-only input
// scripts and standard output scripts.
bool IsStandardTransaction(const CTransaction& tx, std::string* reason);

// refactor addr relay
// rename socket timeouts for older peers
// clarify merkle branch build
// split wallet key encryption in the RPC path
#endif
