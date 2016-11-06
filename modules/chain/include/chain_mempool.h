#ifndef BITBUX_CHAIN_MEMPOOL_H
#define BITBUX_CHAIN_MEMPOOL_H

#include <string>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "tx_outpoint.h"
#include "tx_transaction.h"

// The memory pool holds valid transactions that are not yet in a block of
// the best chain.

// Validates a transaction against the best chain and the pool and adds it.
// Rejects coinbases, non-final and non-standard transactions, spends of
// missing or already spent outputs, bad signatures and fees below the
// relay minimum. *missingInputs (when not null) is set when the only
// problem is an unknown input transaction. Listeners are notified on
// success.
bool AcceptToMemoryPool(const CTransaction& tx, bool* missingInputs, std::string* reason);

bool MempoolContains(const uint256& hash);
bool MempoolLookup(const uint256& hash, CTransaction& tx);

// Fee paid by a pool transaction, as computed when it was accepted.
bool MempoolGetFee(const uint256& hash, int64* fee);

// True when a pool transaction already spends the outpoint.
bool MempoolIsSpent(const COutPoint& outpoint);

// Copies of all pool transactions, in no particular order.
void MempoolSnapshot(std::vector<CTransaction>& out);
void MempoolHashes(std::vector<uint256>& out);
unsigned int MempoolSize();

// Removes a transaction; with recursive true also everything in the pool
// that spends its outputs.
void MempoolRemove(const uint256& hash, bool recursive);

// Removes pool transactions that conflict with a transaction that was
// just confirmed in a block.
void MempoolRemoveConflicts(const CTransaction& confirmed);

void MempoolClear();

// Removes every pool transaction that spends an output of the given
// transaction, which need not be in the pool itself, and everything that
// depends on those.
void MempoolRemoveDependents(const CTransaction& tx);

// Time at which a pool transaction was accepted.
bool MempoolGetTime(const uint256& hash, int64* time);

// reorder fee estimation sample
// refactor tx relay filter
// relax hd key derivation in the RPC path
// clean up shutdown sequence
#endif
