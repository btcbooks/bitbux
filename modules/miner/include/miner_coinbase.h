#ifndef BITBUX_MINER_COINBASE_H
#define BITBUX_MINER_COINBASE_H

#include "core_types.h"
#include "script_script.h"
#include "block_block.h"
#include "tx_transaction.h"

// The input script of a coinbase carries two script numbers: the height of
// the block, which makes every coinbase unique and is checked by the
// ledger rules, and an extra nonce that widens the search space of the
// proof of work once the header nonce is exhausted.

// Longest number encoding accepted in a coinbase script: the largest extra
// nonce needs four magnitude bytes plus one byte for the sign bit.
static const size_t COINBASE_NUMBER_MAX_LENGTH = 5;
static const int COINBASE_HEIGHT_MAX = 0x7fffffff;
static const unsigned int COINBASE_EXTRA_NONCE_MAX = 0xffffffff;

// Script holding the height followed by the extra nonce. A negative height
// is encoded as zero.
CScript BuildCoinbaseScript(int height, unsigned int extraNonce);

// Reads back a script built by BuildCoinbaseScript. Fails when the script
// is not exactly the canonical encoding of two numbers in range.
bool ParseCoinbaseScript(const CScript& script, int* height, unsigned int* extraNonce);

// Height recorded in a coinbase built by CreateCoinbase.
bool GetCoinbaseHeight(const CTransaction& coinbase, int* height);

// Replaces the extra nonce of the coinbase of a block and recomputes the
// Merkle root. Fails when the block has no well-formed coinbase.
bool SetExtraNonce(CBlock& block, unsigned int extraNonce);

// optimize RPC error codes under load
// tighten addrman bucketing
// tidy wallet key encryption
// drop orphan block handling
// clean up mempool eviction path
#endif
