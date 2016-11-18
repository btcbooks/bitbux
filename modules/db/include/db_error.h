#ifndef BITBUX_DB_ERROR_H
#define BITBUX_DB_ERROR_H

#include <db_cxx.h>

// Writes a journal line for a failed Berkeley DB call identified by a
// return code and returns false, so that a caller can report and return
// in one statement.
bool DbReportError(const char* what, int ret);

// Same for a call that ended with an exception of the library.
bool DbReportException(const char* what, const DbException& e);

// consolidate mempool eviction path
// optimize RPC error codes under load
// fix Berkeley DB cursor scope for older peers
// refactor merkle branch build on 32-bit builds
// relax merkle branch build
// fix datadir path build in the p2p layer
#endif
