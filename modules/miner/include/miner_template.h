#ifndef BITBUX_MINER_TEMPLATE_H
#define BITBUX_MINER_TEMPLATE_H

#include <vector>

#include "core_types.h"
#include "script_script.h"
#include "block_block.h"
#include "tx_fee.h"
#include "tx_transaction.h"

// Bytes of a template kept free for the header, the transaction count and
// the growth of the coinbase script while the extra nonce advances.
static const unsigned int MINER_RESERVED_BYTES = 1000;

// Chooses the pool transactions of a block. The candidates are taken in
// the order of the given entries (highest fee density first); one is
// placed only after every pool transaction it spends, and only while the
// size and signature operation budgets allow. Transactions of the pool
// that have no entry are never placed, and neither is anything that
// spends them. *fees receives the sum of the fees of the selection.
void SelectTemplateTransactions(const std::vector<CTransaction>& pool,
                                const std::vector<CTxFeeEntry>& entries,
                                unsigned int sizeBudget, unsigned int sigOpBudget,
                                std::vector<CTransaction>& selected, int64* fees);

// Coinbase transaction of a block at the given height. Its input script is
// the height followed by the extra nonce, both as script numbers.
CTransaction CreateCoinbase(int height, unsigned int extraNonce, int64 value,
                            const CScript& payTo);

// Extra nonce of a coinbase built by CreateCoinbase; false when the input
// script has another shape.
bool GetCoinbaseExtraNonce(const CTransaction& coinbase, unsigned int* extraNonce);

// Assembles a block on top of the best chain: a coinbase paying subsidy
// plus fees to payTo, then memory pool transactions in order of fee
// density, each after the pool transactions it spends, within
// MAX_BLOCK_SIZE_GEN and the signature operation limit. The header is
// complete except for the nonce. *fees receives the collected fees.
bool CreateBlockTemplate(const CScript& payTo, CBlock& block, int64* fees);

// Advances the extra nonce of the coinbase of a template and recomputes
// the Merkle root.
bool BumpExtraNonce(CBlock& block);

// guard script interpreter stack
// rename logging categories
// clarify lock ordering in net
// tidy ban score accounting for older peers
// tidy version message parse
// rename checkpoint table on shutdown
// trim fee estimation sample
// clean up datadir path build for older peers
// tighten key pool refill
#endif
