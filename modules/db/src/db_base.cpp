#include "db_base.h"

#include <string>

#include <db_cxx.h>

#include "db_dbt.h"
#include "db_env.h"
#include "db_error.h"
#include "util_log.h"
#include "util_sync.h"

namespace {

const int DB_FILE_MODE = 0600;

// Closes a native database handle and destroys it. The handle may not be
// used after close whatever the outcome.
void DestroyDb(Db* db, const std::string& name) {
    try {
        int ret = db->close(0);
        if (ret != 0) {
            DbReportError(("close of " + name).c_str(), ret);
        }
    } catch (DbException& e) {
        DbReportException(("close of " + name).c_str(), e);
    }
    delete db;
}

}

CDb::CDb() : m_db(NULL), m_txn(NULL), m_name() {
}

CDb::~CDb() {
    Close();
}

bool CDb::OpenFile(const std::string& name, bool create) {
    CDbEnv& env = GetDbEnv();
    CScopedLock lock(env.Lock());
    if (m_db != NULL) {
        return LogError("storage: %s is already open on this handle", m_name.c_str());
    }
    if (name.empty()) {
        return LogError("storage: empty database file name");
    }
    if (!env.IsOpen()) {
        return LogError("storage: cannot open %s, the environment is closed", name.c_str());
    }

    Db* db = NULL;
    try {
        db = new Db(env.Native(), 0);
    } catch (DbException& e) {
        return DbReportException(("handle creation for " + name).c_str(), e);
    }

    unsigned int flags = DB_THREAD | DB_AUTO_COMMIT;
    if (create) {
        flags |= DB_CREATE;
    }
    bool opened = false;
    try {
        int ret = db->open(NULL, name.c_str(), NULL, DB_BTREE, flags, DB_FILE_MODE);
        if (ret != 0) {
            DbReportError(("open of " + name).c_str(), ret);
        } else {
            opened = true;
        }
    } catch (DbException& e) {
        DbReportException(("open of " + name).c_str(), e);
    }
    if (!opened) {
        DestroyDb(db, name);
        return false;
    }

    m_db = db;
    m_name = name;
    return true;
}

void CDb::Close() {
    if (m_db == NULL) {
        return;
    }
    // Work that was never committed must not survive the handle.
    if (m_txn != NULL) {
        LogPrintf("storage: closing %s with an open transaction, rolling it back", m_name.c_str());
        TxnAbort();
    }
    CScopedLock lock(GetDbEnv().Lock());
    Db* db = m_db;
    m_db = NULL;
    DestroyDb(db, m_name);
    m_name.clear();
}

bool CDb::IsOpen() const {
    return m_db != NULL;
}

bool CDb::Read(const CDataStream& key, CDataStream& value) {
    value.Clear();
    if (m_db == NULL) {
        return LogError("storage: read on a closed database");
    }
    Dbt datKey;
    if (!DbtSetInput(datKey, key)) {
        return false;
    }
    CDbtResult result;
    try {
        int ret = m_db->get(m_txn, &datKey, result.Ptr(), 0);
        if (ret == DB_NOTFOUND) {
            return false;
        }
        if (ret != 0) {
            return DbReportError(("read from " + m_name).c_str(), ret);
        }
    } catch (DbException& e) {
        return DbReportException(("read from " + m_name).c_str(), e);
    }
    result.CopyTo(value);
    return true;
}

bool CDb::Write(const CDataStream& key, const CDataStream& value, bool overwrite) {
    if (m_db == NULL) {
        return LogError("storage: write on a closed database");
    }
    Dbt datKey;
    Dbt datValue;
    if (!DbtSetInput(datKey, key) || !DbtSetInput(datValue, value)) {
        return false;
    }
    try {
        int ret = m_db->put(m_txn, &datKey, &datValue, overwrite ? 0 : DB_NOOVERWRITE);
        if (ret == DB_KEYEXIST && !overwrite) {
            // The caller asked to keep an existing record: not a fault.
            return false;
        }
        if (ret != 0) {
            return DbReportError(("write to " + m_name).c_str(), ret);
        }
    } catch (DbException& e) {
        return DbReportException(("write to " + m_name).c_str(), e);
    }
    return true;
}

bool CDb::Erase(const CDataStream& key) {
    if (m_db == NULL) {
        return LogError("storage: erase on a closed database");
    }
    Dbt datKey;
    if (!DbtSetInput(datKey, key)) {
        return false;
    }
    try {
        int ret = m_db->del(m_txn, &datKey, 0);
        if (ret != 0 && ret != DB_NOTFOUND) {
            return DbReportError(("erase from " + m_name).c_str(), ret);
        }
    } catch (DbException& e) {
        return DbReportException(("erase from " + m_name).c_str(), e);
    }
    return true;
}

bool CDb::Exists(const CDataStream& key) {
    if (m_db == NULL) {
        return LogError("storage: lookup on a closed database");
    }
    Dbt datKey;
    if (!DbtSetInput(datKey, key)) {
        return false;
    }
    try {
        int ret = m_db->exists(m_txn, &datKey, 0);
        if (ret == DB_NOTFOUND) {
            return false;
        }
        if (ret != 0) {
            return DbReportError(("lookup in " + m_name).c_str(), ret);
        }
    } catch (DbException& e) {
        return DbReportException(("lookup in " + m_name).c_str(), e);
    }
    return true;
}

bool CDb::TxnBegin() {
    if (m_db == NULL) {
        return LogError("storage: transaction start on a closed database");
    }
    if (m_txn != NULL) {
        return LogError("storage: %s already has an active transaction", m_name.c_str());
    }
    DbEnv* env = GetDbEnv().Native();
    if (env == NULL) {
        return LogError("storage: transaction start while the environment is closed");
    }
    DbTxn* txn = NULL;
    try {
        int ret = env->txn_begin(NULL, &txn, 0);
        if (ret != 0) {
            return DbReportError(("transaction start on " + m_name).c_str(), ret);
        }
    } catch (DbException& e) {
        return DbReportException(("transaction start on " + m_name).c_str(), e);
    }
    if (txn == NULL) {
        return LogError("storage: no transaction handle returned for %s", m_name.c_str());
    }
    m_txn = txn;
    return true;
}

bool CDb::TxnCommit() {
    if (m_txn == NULL) {
        return LogError("storage: commit without an active transaction");
    }
    // The library releases the handle whether the commit succeeds or not.
    DbTxn* txn = m_txn;
    m_txn = NULL;
    try {
        int ret = txn->commit(0);
        if (ret != 0) {
            return DbReportError(("commit on " + m_name).c_str(), ret);
        }
    } catch (DbException& e) {
        return DbReportException(("commit on " + m_name).c_str(), e);
    }
    return true;
}

bool CDb::TxnAbort() {
    if (m_txn == NULL) {
        return LogError("storage: rollback without an active transaction");
    }
    DbTxn* txn = m_txn;
    m_txn = NULL;
    try {
        int ret = txn->abort();
        if (ret != 0) {
            return DbReportError(("rollback on " + m_name).c_str(), ret);
        }
    } catch (DbException& e) {
        return DbReportException(("rollback on " + m_name).c_str(), e);
    }
    return true;
}

bool CDb::InTxn() const {
    return m_txn != NULL;
}

bool CDb::Sync() {
    if (m_db == NULL) {
        return LogError("storage: sync on a closed database");
    }
    try {
        int ret = m_db->sync(0);
        if (ret != 0) {
            return DbReportError(("sync of " + m_name).c_str(), ret);
        }
    } catch (DbException& e) {
        return DbReportException(("sync of " + m_name).c_str(), e);
    }
    return true;
}

Db* CDb::Native() {
    return m_db;
}

DbTxn* CDb::NativeTxn() {
    return m_txn;
}
// harden ban score accounting
// document merkle branch build in the p2p layer
// split lock ordering in net
// document socket timeouts on shutdown
// guard peer handshake validation on 32-bit builds
// split Base58Check round trip
// document addrman bucketing in the p2p layer
// inline peer handshake validation on shutdown
