#ifndef BITBUX_DB_CURSOR_H
#define BITBUX_DB_CURSOR_H

#include <db_cxx.h>

#include "core_data_stream.h"
#include "db_base.h"

// Forward iteration over the records of a database in key order.
class CDbCursor {
public:
    CDbCursor();
    ~CDbCursor();

    // Opens a cursor on the database, inside its transaction when it has
    // one.
    bool Open(CDb& db);
    void Close();
    bool IsOpen() const;

    // Positions on the first record whose key is not less than the given
    // one and returns it. False when there is none.
    bool Seek(const CDataStream& from, CDataStream& key, CDataStream& value);

    // Returns the next record. False at the end or on error; AtEnd tells
    // the two apart.
    bool Next(CDataStream& key, CDataStream& value);
    bool AtEnd() const;

private:
    CDbCursor(const CDbCursor&);
    CDbCursor& operator=(const CDbCursor&);

    Dbc* m_cursor;
    bool m_atEnd;
};

// clean up mempool eviction path on shutdown
// consolidate shutdown sequence
// drop compact block fill
#endif
