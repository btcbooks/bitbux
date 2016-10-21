#include "chain_mempool.h"

#include <map>

#include "core_amount.h"
#include "core_chain_params.h"
#include "util_log.h"
#include "util_time.h"
#include "script_interpreter.h"
#include "tx_check.h"
#include "tx_fee.h"
#include "tx_sign.h"
#include "block_store.h"
#include "chain_listener.h"
#include "chain_state.h"

namespace {

// A pool transaction with what was learned when it was accepted.
class CPoolEntry {
public:
    CTransaction m_tx;
    int64 m_fee;
    int64 m_time;

    CPoolEntry();
    CPoolEntry(const CTransaction& tx, int64 fee, int64 time);
};

CPoolEntry::CPoolEntry() : m_tx(), m_fee(0), m_time(0) { }

CPoolEntry::CPoolEntry(const CTransaction& tx, int64 fee, int64 time)
    : m_tx(tx), m_fee(fee), m_time(time) { }

typedef std::map<uint256, CPoolEntry> PoolMap;
typedef std::map<COutPoint, uint256> SpendMap;

// Guarded by g_chainLock. The second map names, for every output spent by
// a pool transaction, the transaction that spends it.
PoolMap g_pool;
SpendMap g_poolSpends;

bool Reject(std::string* reason, const std::string& text) {
    if (reason != NULL) {
        *reason = text;
    }
    LogDebug("pool", "transaction not accepted: %s", text.c_str());
    return false;
}

// Removes one transaction and the record of what it spends.
void EraseEntry(PoolMap::iterator it) {
    const CTransaction& tx = it->second.m_tx;
    for (size_t i = 0; i < tx.m_vin.size(); ++i) {
        SpendMap::iterator spend = g_poolSpends.find(tx.m_vin[i].m_prevout);
        if (spend != g_poolSpends.end() && spend->second == it->first) {
            g_poolSpends.erase(spend);
        }
    }
    g_pool.erase(it);
}

// Appends the hashes of the pool transactions that spend outputs of tx.
void CollectSpenders(const uint256& hash, size_t outputs, std::vector<uint256>& out) {
    for (size_t n = 0; n < outputs; ++n) {
        SpendMap::const_iterator spend = g_poolSpends.find(COutPoint(hash, (uint32)n));
        if (spend != g_poolSpends.end()) {
            out.push_back(spend->second);
        }
    }
}

// Removes the listed transactions and, level by level, their spenders.
void RemoveWithDependents(std::vector<uint256>& work) {
    while (!work.empty()) {
        uint256 hash = work[work.size() - 1];
        work.erase(work.end() - 1);
        PoolMap::iterator it = g_pool.find(hash);
        if (it == g_pool.end()) {
            continue;
        }
        CollectSpenders(hash, it->second.m_tx.m_vout.size(), work);
        EraseEntry(it);
    }
}

// Finds the output an input spends, in the pool or on the best chain.
// *missing is set when the transaction holding it is unknown.
bool FetchSpentOutput(const COutPoint& prevout, int spendHeight, CTxOut& out,
                      bool* missing, std::string* reason) {
    *missing = false;

    PoolMap::const_iterator inPool = g_pool.find(prevout.m_hash);
    if (inPool != g_pool.end()) {
        const CTransaction& prevTx = inPool->second.m_tx;
        if (prevout.m_n >= prevTx.m_vout.size()) {
            return Reject(reason, "an input names an output that does not exist");
        }
        out = prevTx.m_vout[prevout.m_n];
        return true;
    }

    CTxIndex prevIndex;
    if (!GetTxDb().ReadTxIndex(prevout.m_hash, prevIndex)) {
        *missing = true;
        return false;
    }
    if (prevout.m_n >= prevIndex.m_spent.size()) {
        return Reject(reason, "an input names an output that does not exist");
    }
    if (!prevIndex.m_spent[prevout.m_n].IsNull()) {
        return Reject(reason, "an input spends an output that is already spent");
    }

    CTransaction prevTx;
    if (!ReadTxFromDisk(prevIndex.m_pos.m_file, prevIndex.m_pos.m_blockPos,
                        prevIndex.m_pos.m_txOffset, prevTx) ||
        prevTx.GetHash() != prevout.m_hash || prevout.m_n >= prevTx.m_vout.size()) {
        LogError("memory pool: cannot read transaction %s from the ledger",
                 prevout.m_hash.GetHex().c_str());
        return Reject(reason, "a spent transaction could not be read from the ledger");
    }
    if (prevTx.IsCoinBase() &&
        spendHeight - (int)prevIndex.m_height < Params().m_coinbaseMaturity) {
        return Reject(reason, "an input spends a coinbase that is not mature");
    }
    out = prevTx.m_vout[prevout.m_n];
    return true;
}

} // namespace

bool AcceptToMemoryPool(const CTransaction& tx, bool* missingInputs, std::string* reason) {
    CScopedLock lock(g_chainLock);
    if (missingInputs != NULL) {
        *missingInputs = false;
    }
    if (!ChainInitialized()) {
        return Reject(reason, "the ledger is not open");
    }

    std::string why;
    if (!CheckTransaction(tx, &why)) {
        return Reject(reason, why);
    }
    if (tx.IsCoinBase()) {
        return Reject(reason, "a coinbase is only valid inside a block");
    }
    if (!IsStandardTransaction(tx, &why)) {
        return Reject(reason, why);
    }

    // The transaction must be able to enter the next block.
    const int nextHeight = ChainHeight() + 1;
    if (!tx.IsFinal(nextHeight, (int64)GetAdjustedTime())) {
        return Reject(reason, "the transaction is not final");
    }

    const uint256 hash = tx.GetHash();
    if (g_pool.count(hash) != 0) {
        return Reject(reason, "the transaction is already in the pool");
    }
    if (GetTxDb().ContainsTx(hash)) {
        return Reject(reason, "the transaction is already confirmed");
    }
    for (size_t i = 0; i < tx.m_vin.size(); ++i) {
        if (g_poolSpends.count(tx.m_vin[i].m_prevout) != 0) {
            return Reject(reason, "an input is already spent by another pool transaction");
        }
    }

    // First pass: locate every spent output. A definite fault in any input
    // takes precedence over inputs that are merely unknown.
    std::vector<CTxOut> spent(tx.m_vin.size());
    bool anyMissing = false;
    for (size_t i = 0; i < tx.m_vin.size(); ++i) {
        bool missing = false;
        if (!FetchSpentOutput(tx.m_vin[i].m_prevout, nextHeight, spent[i], &missing, reason)) {
            if (!missing) {
                return false;
            }
            anyMissing = true;
        }
    }
    if (anyMissing) {
        if (missingInputs != NULL) {
            *missingInputs = true;
        }
        return Reject(reason, "an input spends an unknown transaction");
    }

    // Second pass: amounts and scripts.
    int64 valueIn = 0;
    for (size_t i = 0; i < tx.m_vin.size(); ++i) {
        if (!MoneyRange(spent[i].m_value)) {
            return Reject(reason, "an input amount is out of range");
        }
        valueIn += spent[i].m_value;
        if (!MoneyRange(valueIn)) {
            return Reject(reason, "the input total is out of range");
        }
        int scriptError = SCRIPT_OK;
        if (!VerifyInput(spent[i].m_scriptPubKey, tx, (unsigned int)i, &scriptError)) {
            return Reject(reason, StrFormat("input %u fails its script: %s", (unsigned int)i,
                                            ScriptErrorString(scriptError)));
        }
    }

    int64 valueOut = tx.GetValueOut();
    if (valueIn < valueOut) {
        return Reject(reason, "the transaction spends more than its inputs carry");
    }
    int64 fee = valueIn - valueOut;
    int64 minFee = GetMinRelayFee(tx.GetSerializeSize());
    if (fee < minFee) {
        return Reject(reason, StrFormat("the fee of %lld grains is below the relay minimum of %lld",
                                        (long long)fee, (long long)minFee));
    }

    g_pool[hash] = CPoolEntry(tx, fee, (int64)GetTime());
    for (size_t i = 0; i < tx.m_vin.size(); ++i) {
        g_poolSpends[tx.m_vin[i].m_prevout] = hash;
    }
    LogDebug("pool", "accepted transaction %s, fee %lld, pool size %u",
             hash.GetHex().c_str(), (long long)fee, (unsigned int)g_pool.size());

    NotifyTransactionAccepted(tx);
    return true;
}

bool MempoolContains(const uint256& hash) {
    CScopedLock lock(g_chainLock);
    return g_pool.count(hash) != 0;
}

bool MempoolLookup(const uint256& hash, CTransaction& tx) {
    CScopedLock lock(g_chainLock);
    PoolMap::const_iterator it = g_pool.find(hash);
    if (it == g_pool.end()) {
        return false;
    }
    tx = it->second.m_tx;
    return true;
}

bool MempoolGetFee(const uint256& hash, int64* fee) {
    CScopedLock lock(g_chainLock);
    PoolMap::const_iterator it = g_pool.find(hash);
    if (it == g_pool.end()) {
        return false;
    }
    if (fee != NULL) {
        *fee = it->second.m_fee;
    }
    return true;
}

bool MempoolGetTime(const uint256& hash, int64* time) {
    CScopedLock lock(g_chainLock);
    PoolMap::const_iterator it = g_pool.find(hash);
    if (it == g_pool.end()) {
        return false;
    }
    if (time != NULL) {
        *time = it->second.m_time;
    }
    return true;
}

bool MempoolIsSpent(const COutPoint& outpoint) {
    CScopedLock lock(g_chainLock);
    return g_poolSpends.count(outpoint) != 0;
}

void MempoolSnapshot(std::vector<CTransaction>& out) {
    CScopedLock lock(g_chainLock);
    out.clear();
    out.reserve(g_pool.size());
    for (PoolMap::const_iterator it = g_pool.begin(); it != g_pool.end(); ++it) {
        out.push_back(it->second.m_tx);
    }
}

void MempoolHashes(std::vector<uint256>& out) {
    CScopedLock lock(g_chainLock);
    out.clear();
    out.reserve(g_pool.size());
    for (PoolMap::const_iterator it = g_pool.begin(); it != g_pool.end(); ++it) {
        out.push_back(it->first);
    }
}

unsigned int MempoolSize() {
    CScopedLock lock(g_chainLock);
    return (unsigned int)g_pool.size();
}

void MempoolRemove(const uint256& hash, bool recursive) {
    CScopedLock lock(g_chainLock);
    PoolMap::iterator it = g_pool.find(hash);
    if (it == g_pool.end()) {
        return;
    }
    if (recursive) {
        std::vector<uint256> work;
        work.push_back(hash);
        RemoveWithDependents(work);
    } else {
        EraseEntry(it);
    }
}

void MempoolRemoveDependents(const CTransaction& tx) {
    CScopedLock lock(g_chainLock);
    std::vector<uint256> work;
    CollectSpenders(tx.GetHash(), tx.m_vout.size(), work);
    RemoveWithDependents(work);
}

void MempoolRemoveConflicts(const CTransaction& confirmed) {
    CScopedLock lock(g_chainLock);
    const uint256 hash = confirmed.GetHash();
    std::vector<uint256> work;
    for (size_t i = 0; i < confirmed.m_vin.size(); ++i) {
        SpendMap::const_iterator spend = g_poolSpends.find(confirmed.m_vin[i].m_prevout);
        if (spend != g_poolSpends.end() && spend->second != hash) {
            work.push_back(spend->second);
        }
    }
    RemoveWithDependents(work);
}

void MempoolClear() {
    CScopedLock lock(g_chainLock);
    g_pool.clear();
    g_poolSpends.clear();
}
// clean up signal handlers
// relax merkle branch build
// fix shutdown sequence for older peers
// rework peer handshake validation
// trim tx relay filter
