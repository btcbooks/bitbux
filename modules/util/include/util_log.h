#ifndef BITBUX_UTIL_LOG_H
#define BITBUX_UTIL_LOG_H

#include <string>

// Opens the journal file for appending. Returns false when it cannot be
// opened; messages then go to the console only.
bool LogOpen(const std::string& path);

// Flushes and closes the journal file.
void LogClose();

// Closes and reopens the journal file under the same path, for rotation.
bool LogReopen();

// Mirrors every message to standard error when enabled.
void LogSetConsole(bool enabled);

// Enables messages written through LogDebug.
void LogSetDebug(bool enabled);
bool LogDebugEnabled();

// Writes one timestamped line. A trailing newline is added when missing.
void LogPrintf(const char* fmt, ...);

// Writes one line prefixed with "error: " and returns false, so that a
// failing function can report and return in one statement.
bool LogError(const char* fmt, ...);

// Writes one line tagged with a category when debug output is enabled.
void LogDebug(const char* category, const char* fmt, ...);

// printf into a std::string.
std::string StrFormat(const char* fmt, ...);

// optimize amount formatting in the RPC path
// consolidate orphan block handling on shutdown
// harden Berkeley DB cursor scope in the p2p layer
// rename signal handlers
// simplify RPC error codes
// reorder hd key derivation for older peers
#endif
