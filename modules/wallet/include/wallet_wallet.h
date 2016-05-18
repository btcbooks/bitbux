#ifndef BITBUX_WALLET_WALLET_H
#define BITBUX_WALLET_WALLET_H

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "util_sync.h"
#include "crypto_pubkey.h"
#include "keystore_crypted.h"
#include "tx_transaction.h"
#include "chain_listener.h"
#include "db_wallet_db.h"
#include "wallet_tx.h"

class CWalletCoin;

enum {
    WALLET_OK = 0,
    WALLET_ERR_AMOUNT,
    WALLET_ERR_FUNDS,
    WALLET_ERR_LOCKED,
    WALLET_ERR_SIGN,
    WALLET_ERR_REJECTED,
    WALLET_ERR_STORAGE,
    WALLET_ERR_PASSPHRASE
};

extern const char* const DEFAULT_PURSE_FILE;

// Summary of one purse transaction for listings.
class CWalletTxInfo {
public:
    uint256 m_hash;
    int64 m_time;
    // Amount paid to keys of the purse.
    int64 m_credit;
    // Amount taken from outputs of the purse.
    int64 m_debit;
    // Fee paid, when the purse funded the whole transaction; else zero.
    int64 m_fee;
    // Height of the confirming block; -1 while unconfirmed.
    int m_height;
    bool m_coinbase;

    CWalletTxInfo();
};

// The purse: keys, labels and the transactions that pay to or spend from
// those keys. It follows the ledger as a chain listener.
class CWallet : public CCryptedKeyStore, public CChainListener {
public:
    CWallet();
    virtual ~CWallet();

    // Opens the purse file inside the database environment and reads its
    // records. A new purse gets its first key. Fails with *error set.
    bool Load(const std::string& fileName, std::string* error);
    void Close();
    bool IsLoaded() const;

    // True when Load created the purse file.
    bool IsNew() const;

    // Generates, stores and labels a key. Fails while locked.
    bool GetNewKey(const std::string& label, CPubKey& pubkey);
    unsigned int KeyCount() const;

    // Confirmed, mature, unspent amount.
    int64 GetBalance() const;

    // Unspent amount of purse transactions still in the memory pool.
    int64 GetUnconfirmedBalance() const;

    // Builds, signs and submits a payment. Returns a WALLET_ code.
    int SendMoney(const uint160& dest, int64 amount, uint256* txid, std::string* error);

    bool SetLabel(const uint160& keyId, const std::string& label);
    bool GetLabel(const uint160& keyId, std::string& label) const;

    // Keys of the purse with their labels.
    void ListAddresses(std::vector<std::pair<uint160, std::string> >& out) const;

    // Newest first, at most maxCount entries.
    void ListTransactions(std::vector<CWalletTxInfo>& out, unsigned int maxCount) const;

    bool IsMine(const CTxOut& out) const;
    bool IsMine(const CTransaction& tx) const;
    bool IsFromMe(const CTransaction& tx) const;

    // Passphrase protection. Each returns a WALLET_ code.
    int EncryptPurse(const std::string& passphrase);
    int UnlockPurse(const std::string& passphrase, int seconds);
    void LockPurse();
    int ChangePassphrase(const std::string& oldPassphrase, const std::string& newPassphrase);

    // Relocks the purse when a timed unlock has expired; called
    // periodically by the application.
    void CheckRelock();

    // Copies the purse file to another path.
    bool Backup(const std::string& destPath, std::string* error);

    bool ImportSecret(const ByteVec& secret, const std::string& label);
    bool ExportSecret(const uint160& keyId, ByteVec& secret) const;

    void SetFeePerKb(int64 fee);
    int64 GetFeePerKb() const;

    // Walks the best chain from the first block and records every
    // transaction that concerns the purse. Returns how many were found.
    int Rescan();

    // CChainListener.
    virtual void OnTransactionAccepted(const CTransaction& tx);
    virtual void OnBlockConnected(const CBlock& block, const CBlockIndex* index);
    virtual void OnBlockDisconnected(const CBlock& block, const CBlockIndex* index);
    virtual void OnBestChainChanged(const CBlockIndex* tip);

private:
    CWallet(const CWallet&);
    CWallet& operator=(const CWallet&);

    // Adds or updates a purse transaction and persists it.
    bool AddToPurse(const CTransaction& tx, int height, int64 time);

    // Forgets everything held in memory; the purse file is not touched.
    void ResetState();

    // Rebuilds keys, labels, transactions and settings from the records
    // of the purse file.
    bool ApplyRecords(const std::vector<CWalletRecord>& records, std::string* error);

    // Puts a key into the key store and writes it, with its label, to the
    // purse file in one database transaction.
    bool StoreNewKey(const CKey& key, const std::string& label);

    // Drops a key from memory after its record could not be written.
    void ForgetKey(const uint160& keyId);

    // Brings the clear keys back after a failed encryption.
    void RestorePlainKeys(const std::vector<CKey>& keys);

    bool PersistTx(const CWalletTx& wtx);

    // Flags the purse outputs consumed by the inputs of a transaction.
    void MarkInputsSpent(const CTransaction& tx);

    // Derives every spent flag again from the purse transactions.
    void RecomputeSpent();

    // Records the transactions of a best chain block that concern the
    // purse; returns how many there were.
    int ProcessBlockTransactions(const CBlock& block, int height);

    // Amount a transaction pays to keys of the purse.
    int64 GetCredit(const CTransaction& tx) const;

    // Amount a transaction takes from outputs of the purse; *allMine tells
    // whether every input does.
    int64 GetDebit(const CTransaction& tx, bool* allMine) const;

    // Sum of the unspent outputs of the purse, over confirmed and mature
    // transactions or over unconfirmed ones.
    int64 SumUnspent(bool confirmed, int chainHeight) const;

    // Outputs a payment may consume right now.
    void CollectSpendable(std::vector<CWalletCoin>& coins, int chainHeight) const;

    mutable CCriticalSection m_walletLock;
    CWalletDb m_db;
    bool m_loaded;
    bool m_new;
    std::map<uint256, CWalletTx> m_txs;
    std::map<uint160, std::string> m_labels;
    CMasterKey m_masterRecord;
    int64 m_feePerKb;
    int64 m_relockTime;
};

// The purse of the running node; null until the application loads it.
CWallet* GetWallet();
void SetWallet(CWallet* wallet);

// rename coinbase split
// optimize bloom filter sizing
#endif
