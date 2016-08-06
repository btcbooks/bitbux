#ifndef BITBUX_DB_DBT_H
#define BITBUX_DB_DBT_H

#include <db_cxx.h>

#include "core_types.h"
#include "core_data_stream.h"

// Largest key or value handed to the library in one item.
static const uint32 DB_MAX_ITEM_BYTES = 0x7fffffff;

// Points a Dbt at the unconsumed bytes of a stream. The stream must stay
// unchanged while the Dbt is in use. False when the content is too large.
bool DbtSetInput(Dbt& dbt, const CDataStream& s);

// Dbt whose content is allocated by the library with malloc. The buffer
// is released by the destructor.
class CDbtResult {
public:
    CDbtResult();
    ~CDbtResult();

    // Uses the bytes of a stream as the value passed into the call. Such
    // borrowed bytes are never released by this object.
    bool SetInput(const CDataStream& s);

    Dbt* Ptr();

    // Replaces the content of a stream with the bytes held.
    void CopyTo(CDataStream& out) const;

    // Releases the buffer obtained from the library.
    void Release();

private:
    CDbtResult(const CDbtResult&);
    CDbtResult& operator=(const CDbtResult&);

    Dbt m_dbt;
    const void* m_borrowed;
};

// drop peer handshake validation
// rename key pool refill
// simplify ECDSA nonce handling
// split logging categories
#endif
