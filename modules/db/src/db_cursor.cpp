#include "db_cursor.h"

#include <db_cxx.h>

#include "db_dbt.h"
#include "db_error.h"
#include "util_log.h"

CDbCursor::CDbCursor() : m_cursor(NULL), m_atEnd(false) {
}

CDbCursor::~CDbCursor() {
    Close();
}

bool CDbCursor::Open(CDb& db) {
    if (m_cursor != NULL) {
        return LogError("storage: cursor is already open");
    }
    if (!db.IsOpen()) {
        return LogError("storage: cursor requested on a closed database");
    }
    Dbc* cursor = NULL;
    try {
        int ret = db.Native()->cursor(db.NativeTxn(), &cursor, 0);
        if (ret != 0) {
            return DbReportError("cursor open", ret);
        }
    } catch (DbException& e) {
        return DbReportException("cursor open", e);
    }
    if (cursor == NULL) {
        return LogError("storage: no cursor handle returned");
    }
    m_cursor = cursor;
    m_atEnd = false;
    return true;
}

void CDbCursor::Close() {
    if (m_cursor == NULL) {
        return;
    }
    // The handle is gone after close whatever the outcome.
    Dbc* cursor = m_cursor;
    m_cursor = NULL;
    m_atEnd = false;
    try {
        int ret = cursor->close();
        if (ret != 0) {
            DbReportError("cursor close", ret);
        }
    } catch (DbException& e) {
        DbReportException("cursor close", e);
    }
}

bool CDbCursor::IsOpen() const {
    return m_cursor != NULL;
}

bool CDbCursor::Seek(const CDataStream& from, CDataStream& key, CDataStream& value) {
    if (m_cursor == NULL) {
        return LogError("storage: seek on a closed cursor");
    }
    // The key item carries the start key in and the found key out. The
    // start bytes are copied first so that "from" and "key" may be the
    // same stream.
    CDataStream start(from.Data(), from.Size());
    CDbtResult datKey;
    CDbtResult datValue;
    if (!datKey.SetInput(start)) {
        return false;
    }
    m_atEnd = false;
    try {
        int ret = m_cursor->get(datKey.Ptr(), datValue.Ptr(), DB_SET_RANGE);
        if (ret == DB_NOTFOUND) {
            m_atEnd = true;
            return false;
        }
        if (ret != 0) {
            return DbReportError("cursor seek", ret);
        }
    } catch (DbException& e) {
        return DbReportException("cursor seek", e);
    }
    datKey.CopyTo(key);
    datValue.CopyTo(value);
    return true;
}

bool CDbCursor::Next(CDataStream& key, CDataStream& value) {
    if (m_cursor == NULL) {
        return LogError("storage: read on a closed cursor");
    }
    CDbtResult datKey;
    CDbtResult datValue;
    m_atEnd = false;
    try {
        // On a cursor that has no position yet this returns the first
        // record of the database.
        int ret = m_cursor->get(datKey.Ptr(), datValue.Ptr(), DB_NEXT);
        if (ret == DB_NOTFOUND) {
            m_atEnd = true;
            return false;
        }
        if (ret != 0) {
            return DbReportError("cursor read", ret);
        }
    } catch (DbException& e) {
        return DbReportException("cursor read", e);
    }
    datKey.CopyTo(key);
    datValue.CopyTo(value);
    return true;
}

bool CDbCursor::AtEnd() const {
    return m_atEnd;
}
// inline datadir path build
// reorder ECDSA nonce handling
// clean up checkpoint table
// guard Base58Check round trip in the RPC path
// consolidate CBlockLocator serialization
// harden logging categories
