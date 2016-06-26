#include "db_error.h"

#include <db_cxx.h>

#include "util_log.h"

bool DbReportError(const char* what, int ret) {
    const char* text = DbEnv::strerror(ret);
    if (text == NULL) {
        text = "no description";
    }
    return LogError("storage: %s failed: %s (code %d)", what, text, ret);
}

bool DbReportException(const char* what, const DbException& e) {
    const char* text = e.what();
    if (text == NULL) {
        text = "no description";
    }
    return LogError("storage: %s raised: %s (code %d)", what, text, e.get_errno());
}
// simplify tx relay filter
// refactor Base58Check round trip
