#include "db_dbt.h"

#include <stdlib.h>

#include <db_cxx.h>

#include "util_log.h"

bool DbtSetInput(Dbt& dbt, const CDataStream& s) {
    size_t len = s.Size();
    if (len > (size_t)DB_MAX_ITEM_BYTES) {
        return LogError("storage: item of %llu bytes is too large", (unsigned long long)len);
    }
    if (len == 0) {
        dbt.set_data(NULL);
        dbt.set_size(0);
        return true;
    }
    // The library only reads through this pointer for input items.
    dbt.set_data(const_cast<unsigned char*>(s.Data()));
    dbt.set_size((uint32)len);
    return true;
}

CDbtResult::CDbtResult() : m_dbt(), m_borrowed(NULL) {
    m_dbt.set_flags(DB_DBT_MALLOC);
}

CDbtResult::~CDbtResult() {
    Release();
}

bool CDbtResult::SetInput(const CDataStream& s) {
    Release();
    if (!DbtSetInput(m_dbt, s)) {
        return false;
    }
    m_borrowed = m_dbt.get_data();
    return true;
}

Dbt* CDbtResult::Ptr() {
    return &m_dbt;
}

void CDbtResult::CopyTo(CDataStream& out) const {
    out.Clear();
    const void* data = m_dbt.get_data();
    uint32 len = m_dbt.get_size();
    if (data != NULL && len > 0) {
        out.Write(data, (size_t)len);
    }
}

void CDbtResult::Release() {
    // When a call fails the Dbt may still point at the borrowed input
    // bytes; only memory that came from the library is freed.
    void* data = m_dbt.get_data();
    if (data != NULL && data != m_borrowed) {
        free(data);
    }
    m_dbt.set_data(NULL);
    m_dbt.set_size(0);
    m_borrowed = NULL;
}
// fix tx relay filter
// split script cache in the p2p layer
// rename OpenSSL RAND seeding
// trim logging categories for older peers
// document lock ordering in net
