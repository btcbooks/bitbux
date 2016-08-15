#include "chain_connect.h"

#include <vector>

#include "core_amount.h"
#include "core_chain_params.h"
#include "util_log.h"
#include "script_interpreter.h"
#include "tx_sign.h"
#include "tx_transaction.h"
#include "block_store.h"
#include "chain_state.h"

namespace {

void SetReason(std::string* reason, const std::string& text) {
    if (reason != NULL) {
        *reason = text;
    }
}

// Position of transaction i of a stored block.
CDiskTxPos TxPosition(const CBlock& block, const CBlockIndex* index, unsigned int i) {
    return CDiskTxPos((int32)index->m_file, index->m_blockPos, (uint32)block.GetTxOffset(i));
}

// Checks the inputs of one non-coinbase transaction of a block against the
// view, marks the outputs it spends and reports the fee it pays.
int ConnectInputs(const CBlock& block, const CBlockIndex* index, unsigned int txPos,
                  const std::map<uint256, unsigned int>& earlier, CTxIndexView& view,
                  int64* fee, std::string* reason) {
    const CTransaction& tx = block.m_vtx[txPos];
    const CDiskTxPos spenderPos = TxPosition(block, index, txPos);
    const int maturity = Params().m_coinbaseMaturity;
    int64 valueIn = 0;

    for (unsigned int i = 0; i < tx.m_vin.size(); ++i) {
        const COutPoint& prevout = tx.m_vin[i].m_prevout;

        CTxIndex prevIndex;
        if (!view.Get(prevout.m_hash, prevIndex)) {
            SetReason(reason, StrFormat("input %u of %s spends an unknown transaction",
                                        i, tx.GetHash().GetHex().c_str()));
            return CONNECT_INVALID;
        }
        if (prevout.m_n >= prevIndex.m_spent.size()) {
            SetReason(reason, StrFormat("input %u of %s names an output that does not exist",
                                        i, tx.GetHash().GetHex().c_str()));
            return CONNECT_INVALID;
        }
        if (!prevIndex.m_spent[prevout.m_n].IsNull()) {
            SetReason(reason, StrFormat("input %u of %s spends an output that is already spent",
                                        i, tx.GetHash().GetHex().c_str()));
            return CONNECT_INVALID;
        }

        // The spent transaction is either earlier in this very block or in
        // a block that is already stored.
        CTransaction prevTx;
        std::map<uint256, unsigned int>::const_iterator inBlock = earlier.find(prevout.m_hash);
        if (inBlock != earlier.end()) {
            prevTx = block.m_vtx[inBlock->second];
        } else {
            if (!ReadTxFromDisk(prevIndex.m_pos.m_file, prevIndex.m_pos.m_blockPos,
                                prevIndex.m_pos.m_txOffset, prevTx)) {
                SetReason(reason, "a spent transaction could not be read from the ledger");
                LogError("ConnectBlock: cannot read transaction %s from the ledger",
                         prevout.m_hash.GetHex().c_str());
                return CONNECT_ERROR;
            }
            if (prevTx.GetHash() != prevout.m_hash) {
                SetReason(reason, "the transaction index points at the wrong transaction");
                LogError("ConnectBlock: index entry of %s points at another transaction",
                         prevout.m_hash.GetHex().c_str());
                return CONNECT_ERROR;
            }
        }
        if (prevout.m_n >= prevTx.m_vout.size()) {
            SetReason(reason, "the transaction index disagrees with the stored transaction");
            LogError("ConnectBlock: index entry of %s has more outputs than the transaction",
                     prevout.m_hash.GetHex().c_str());
            return CONNECT_ERROR;
        }

        if (prevTx.IsCoinBase() && index->m_height - (int)prevIndex.m_height < maturity) {
            SetReason(reason, StrFormat("input %u of %s spends a coinbase after %d of %d confirmations",
                                        i, tx.GetHash().GetHex().c_str(),
                                        index->m_height - (int)prevIndex.m_height, maturity));
            return CONNECT_INVALID;
        }

        const CTxOut& prevOut = prevTx.m_vout[prevout.m_n];
        if (!MoneyRange(prevOut.m_value)) {
            SetReason(reason, "an input amount is out of range");
            return CONNECT_INVALID;
        }
        valueIn += prevOut.m_value;
        if (!MoneyRange(valueIn)) {
            SetReason(reason, "the input total is out of range");
            return CONNECT_INVALID;
        }

        int scriptError = SCRIPT_OK;
        if (!VerifyInput(prevOut.m_scriptPubKey, tx, i, &scriptError)) {
            SetReason(reason, StrFormat("input %u of %s fails its script: %s",
                                        i, tx.GetHash().GetHex().c_str(),
                                        ScriptErrorString(scriptError)));
            return CONNECT_INVALID;
        }

        prevIndex.m_spent[prevout.m_n] = spenderPos;
        view.Set(prevout.m_hash, prevIndex);
    }

    int64 valueOut = tx.GetValueOut();
    if (!MoneyRange(valueOut) || valueIn < valueOut) {
        SetReason(reason, StrFormat("transaction %s spends more than its inputs carry",
                                    tx.GetHash().GetHex().c_str()));
        return CONNECT_INVALID;
    }
    *fee = valueIn - valueOut;
    if (!MoneyRange(*fee)) {
        SetReason(reason, "a transaction fee is out of range");
        return CONNECT_INVALID;
    }
    return CONNECT_OK;
}

} // namespace

CTxIndexView::CTxIndexView(CTxDb* db) : m_db(db), m_entries(), m_erased() { }

bool CTxIndexView::Get(const uint256& hash, CTxIndex& index) {
    std::map<uint256, CTxIndex>::const_iterator it = m_entries.find(hash);
    if (it != m_entries.end()) {
        index = it->second;
        return true;
    }
    if (m_erased.count(hash) != 0) {
        return false;
    }
    return m_db->ReadTxIndex(hash, index);
}

void CTxIndexView::Set(const uint256& hash, const CTxIndex& index) {
    m_erased.erase(hash);
    m_entries[hash] = index;
}

void CTxIndexView::Erase(const uint256& hash) {
    m_entries.erase(hash);
    m_erased.insert(hash);
}

bool CTxIndexView::Flush() {
    for (std::set<uint256>::const_iterator it = m_erased.begin(); it != m_erased.end(); ++it) {
        if (!m_db->EraseTxIndex(*it)) {
            return LogError("transaction index: cannot erase the entry of %s",
                            it->GetHex().c_str());
        }
    }
    for (std::map<uint256, CTxIndex>::const_iterator it = m_entries.begin();
         it != m_entries.end(); ++it) {
        if (!m_db->WriteTxIndex(it->first, it->second)) {
            return LogError("transaction index: cannot write the entry of %s",
                            it->first.GetHex().c_str());
        }
    }
    m_entries.clear();
    m_erased.clear();
    return true;
}

unsigned int CTxIndexView::PendingCount() const {
    return (unsigned int)(m_entries.size() + m_erased.size());
}

int ConnectBlock(const CBlock& block, const CBlockIndex* index, CTxIndexView& view,
                 int64* fees, std::string* reason) {
    CScopedLock lock(g_chainLock);
    if (index == NULL || block.m_vtx.empty()) {
        SetReason(reason, "the block has no transactions");
        return CONNECT_INVALID;
    }

    const int height = index->m_height;
    const int64 blockTime = (int64)block.m_header.m_time;
    int64 totalFees = 0;

    // Transactions of this block that were already processed, so that a
    // later transaction can spend an earlier one.
    std::map<uint256, unsigned int> earlier;

    for (unsigned int i = 0; i < block.m_vtx.size(); ++i) {
        const CTransaction& tx = block.m_vtx[i];
        const uint256 hash = tx.GetHash();

        if (!tx.IsFinal(height, blockTime)) {
            SetReason(reason, StrFormat("transaction %s is not final", hash.GetHex().c_str()));
            return CONNECT_INVALID;
        }

        // An entry with unspent outputs must not be replaced: the outputs
        // of the older transaction would become unspendable.
        CTxIndex existing;
        if (view.Get(hash, existing)) {
            for (size_t n = 0; n < existing.m_spent.size(); ++n) {
                if (existing.m_spent[n].IsNull()) {
                    SetReason(reason, StrFormat("transaction %s repeats one that still has unspent outputs",
                                                hash.GetHex().c_str()));
                    return CONNECT_INVALID;
                }
            }
        }

        if (tx.IsCoinBase()) {
            if (i != 0) {
                SetReason(reason, "a coinbase appears after the first transaction");
                return CONNECT_INVALID;
            }
        } else {
            if (i == 0) {
                SetReason(reason, "the first transaction is not a coinbase");
                return CONNECT_INVALID;
            }
            int64 fee = 0;
            int rc = ConnectInputs(block, index, i, earlier, view, &fee, reason);
            if (rc != CONNECT_OK) {
                return rc;
            }
            totalFees += fee;
            if (!MoneyRange(totalFees)) {
                SetReason(reason, "the fee total is out of range");
                return CONNECT_INVALID;
            }
        }

        view.Set(hash, CTxIndex(TxPosition(block, index, i), (int32)height,
                                (unsigned int)tx.m_vout.size()));
        earlier[hash] = i;
    }

    // The coinbase may claim the subsidy of this height plus the fees.
    int64 allowed = GetBlockSubsidy(height, Params()) + totalFees;
    int64 claimed = block.m_vtx[0].GetValueOut();
    if (!MoneyRange(claimed) || claimed > allowed) {
        SetReason(reason, StrFormat("the coinbase claims %lld grains, allowed are %lld",
                                    (long long)claimed, (long long)allowed));
        return CONNECT_INVALID;
    }

    if (fees != NULL) {
        *fees = totalFees;
    }
    return CONNECT_OK;
}

bool DisconnectBlock(const CBlock& block, const CBlockIndex* index, CTxIndexView& view,
                     std::string* reason) {
    CScopedLock lock(g_chainLock);
    if (index == NULL) {
        SetReason(reason, "no block to disconnect");
        return LogError("DisconnectBlock: called without a block");
    }

    // Undo in reverse order so that a transaction spending an earlier one
    // of the same block finds the entry of that one still present.
    for (size_t k = block.m_vtx.size(); k > 0; --k) {
        const CTransaction& tx = block.m_vtx[k - 1];
        const uint256 hash = tx.GetHash();

        if (!tx.IsCoinBase()) {
            for (size_t i = 0; i < tx.m_vin.size(); ++i) {
                const COutPoint& prevout = tx.m_vin[i].m_prevout;
                CTxIndex prevIndex;
                if (!view.Get(prevout.m_hash, prevIndex)) {
                    SetReason(reason, "the index entry of a spent transaction is missing");
                    return LogError("DisconnectBlock: no index entry for %s spent by %s",
                                    prevout.m_hash.GetHex().c_str(), hash.GetHex().c_str());
                }
                if (prevout.m_n >= prevIndex.m_spent.size()) {
                    SetReason(reason, "the index entry of a spent transaction is too short");
                    return LogError("DisconnectBlock: index entry of %s has no output %u",
                                    prevout.m_hash.GetHex().c_str(), (unsigned int)prevout.m_n);
                }
                prevIndex.m_spent[prevout.m_n].SetNull();
                view.Set(prevout.m_hash, prevIndex);
            }
        }
        view.Erase(hash);
    }

    LogDebug("chain", "disconnected block %s at height %d",
             index->m_hash.GetHex().c_str(), index->m_height);
    return true;
}
// rename Base58Check round trip under load
// inline amount formatting during reindex
// consolidate script cache
