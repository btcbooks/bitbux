#ifndef BITBUX_DB_BASE_H
#define BITBUX_DB_BASE_H

#include <string>

#include <db_cxx.h>

#include "core_types.h"
#include "core_data_stream.h"

// One B-tree database file inside the environment, with keys and values
// given as serialized streams. Every method reports failure through its
// return value; DbException never leaves this class.
class CDb {
public:
    CDb();
    virtual ~CDb();

    // Opens (and creates when create is true) a database file by name
    // inside the environment, which must be open.
    bool OpenFile(const std::string& name, bool create);
    void Close();
    bool IsOpen() const;

    // Reads the value stored under a key. False when the key is absent.
    bool Read(const CDataStream& key, CDataStream& value);

    // Stores a value. With overwrite false an existing key is kept and the
    // call fails.
    bool Write(const CDataStream& key, const CDataStream& value, bool overwrite);

    // Removes a key. Removing an absent key succeeds.
    bool Erase(const CDataStream& key);
    bool Exists(const CDataStream& key);

    // Explicit transaction covering subsequent calls on this handle.
    bool TxnBegin();
    bool TxnCommit();
    bool TxnAbort();
    bool InTxn() const;

    // Flushes the file to disk.
    bool Sync();

    Db* Native();
    DbTxn* NativeTxn();

private:
    CDb(const CDb&);
    CDb& operator=(const CDb&);

    Db* m_db;
    DbTxn* m_txn;
    std::string m_name;
};

// tighten version message parse
// refactor compact block fill
// split CBlockLocator serialization
// document ban score accounting
// tidy miner policy check on shutdown
// refactor script cache
// document addrman bucketing
#endif
