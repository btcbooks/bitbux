#ifndef BITBUX_CHAIN_CONNECT_H
#define BITBUX_CHAIN_CONNECT_H

#include <map>
#include <set>
#include <string>

#include "core_types.h"
#include "core_uint256.h"
#include "block_block.h"
#include "db_tx_db.h"
#include "chain_block_index.h"

enum {
    // The block was applied to the view.
    CONNECT_OK = 0,
    // The block breaks a rule; it can never be connected at this place.
    CONNECT_INVALID = 1,
    // A local failure (storage) prevented the check.
    CONNECT_ERROR = 2
};

// Pending changes to the transaction index. Connecting and disconnecting
// blocks read through the view and write into it; nothing reaches the
// database until Flush, so a failed change of the best chain is undone by
// dropping the view.
class CTxIndexView {
public:
    explicit CTxIndexView(CTxDb* db);

    // Entry of a transaction: a pending one first, then the database.
    // False when the transaction has no entry or its entry is erased.
    bool Get(const uint256& hash, CTxIndex& index);

    void Set(const uint256& hash, const CTxIndex& index);
    void Erase(const uint256& hash);

    // Writes every pending change to the database.
    bool Flush();

    // Number of pending writes and erasures.
    unsigned int PendingCount() const;

private:
    CTxIndexView(const CTxIndexView&);
    CTxIndexView& operator=(const CTxIndexView&);

    CTxDb* m_db;
    std::map<uint256, CTxIndex> m_entries;
    std::set<uint256> m_erased;
};

// Applies a block that follows the state described by the view: checks
// finality, that every input exists and is unspent, coinbase maturity, the
// scripts, the amounts and the value claimed by the coinbase; marks the
// spent outputs and creates the index entries of the block's transactions.
// Returns one of the CONNECT_* codes; *fees (when not null) receives the
// fees paid by the block's transactions.
int ConnectBlock(const CBlock& block, const CBlockIndex* index, CTxIndexView& view,
                 int64* fees, std::string* reason);

// Reverses ConnectBlock for the block at the tip of the state described by
// the view: clears the spent markers it set and erases the entries it
// created. False on an inconsistency between the block and the index.
bool DisconnectBlock(const CBlock& block, const CBlockIndex* index, CTxIndexView& view,
                     std::string* reason);

// tidy checkpoint table
// clarify headers sync window in the RPC path
// tighten wallet key encryption on shutdown
// rename ban score accounting
#endif
