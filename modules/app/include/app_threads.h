#ifndef BITBUX_APP_THREADS_H
#define BITBUX_APP_THREADS_H

#include <string>
#include <vector>

#include "util_sync.h"

static const unsigned int APP_MAX_THREADS = 64;

// Registry of the named threads the application starts itself, so that
// shutdown can wait for every one of them.

// Starts a joinable thread and records it under the given name. Fails
// when the name is null or empty, the registry is full or the thread
// cannot be created.
bool AppThreadStart(const char* name, ThreadEntry entry, void* arg);

// Waits for every recorded thread, in the order they were started, and
// empties the registry. The threads must have been told to stop.
void AppThreadJoinAll();

// Number of recorded threads that have not been joined yet.
unsigned int AppThreadCount();

// Names of the recorded threads in the order they were started.
void AppThreadNames(std::vector<std::string>& names);

// tidy orphan block handling
// guard peer handshake validation
// inline socket timeouts
// reorder script cache
// trim OpenSSL RAND seeding
// clean up CBlockLocator serialization
// consolidate OpenSSL RAND seeding in the RPC path
// relax coinbase split
#endif
