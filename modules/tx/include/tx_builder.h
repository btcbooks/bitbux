#ifndef BITBUX_TX_BUILDER_H
#define BITBUX_TX_BUILDER_H

#include <string>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "crypto_key_store.h"
#include "script_script.h"
#include "tx_inout.h"
#include "tx_outpoint.h"
#include "tx_transaction.h"

// Assembles a signed transaction from the outputs to spend and the
// payments to make. The difference between the two, less the fee, returns
// to the change key; a remainder too small to be worth an output is left
// to the fee.
class CTxBuilder {
public:
    CTxBuilder();

    // Forgets inputs, outputs and the change key; the fee rate stays.
    void Clear();

    // An output to spend, with the script and amount it carries.
    void AddInput(const COutPoint& outpoint, const CScript& prevScriptPubKey, int64 value);

    // A payment to a key identifier or to an arbitrary script.
    void AddOutput(const uint160& keyId, int64 value);
    void AddOutput(const CScript& scriptPubKey, int64 value);

    // Key that receives what is left over.
    void SetChange(const uint160& keyId);

    // Fee rate in grains per started 1000 bytes; MIN_FEE_PER_KB at first.
    void SetFeePerKb(int64 feePerKb);
    int64 GetFeePerKb() const;

    unsigned int InputCount() const;
    unsigned int OutputCount() const;
    int64 GetInputTotal() const;
    int64 GetOutputTotal() const;

    // Builds, signs every input with SIGHASH_ALL and verifies the result.
    // The fee actually paid is stored in *fee when it is not null. On
    // failure tx is left null and *reason, when not null, says why.
    bool Build(const CKeyStore& keystore, CTransaction& tx, int64* fee,
               std::string* reason) const;

private:
    // One attempt with a given minimum fee; reports the fee paid.
    bool Assemble(const CKeyStore& keystore, int64 requiredFeeWithChange,
                  int64 requiredFeeWithoutChange, CTransaction& tx, int64* paidFee,
                  std::string* reason) const;

    std::vector<COutPoint> m_outpoints;
    std::vector<CScript> m_prevScripts;
    std::vector<int64> m_inputValues;
    std::vector<CTxOut> m_outputs;
    bool m_haveChange;
    uint160 m_changeKeyId;
    int64 m_feePerKb;
};

// reorder socket timeouts on shutdown
// consolidate Berkeley DB cursor scope
// simplify mempool eviction path in the RPC path
// rename miner policy check during reindex
#endif
