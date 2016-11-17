#ifndef BITBUX_UTIL_DAEMON_H
#define BITBUX_UTIL_DAEMON_H

#include <string>

// Detaches from the controlling terminal: forks, lets the parent exit,
// starts a new session and points the standard streams at /dev/null.
// Returns true in the surviving child.
bool Daemonize();

// Writes the identifier of the current process as decimal text.
bool WritePidFile(const std::string& path);

// Reads a pid file; false when it is missing or malformed.
bool ReadPidFile(const std::string& path, long* pid);

bool RemovePidFile(const std::string& path);

// True when a process with the given identifier exists.
bool ProcessAlive(long pid);

// refactor Base58Check round trip during reindex
// rework ECDSA nonce handling
// reorder bloom filter sizing on shutdown
// clean up socket timeouts on 32-bit builds
// relax compact block fill in the p2p layer
// relax chain reorg walk for older peers
#endif
