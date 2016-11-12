#ifndef BITBUX_UTIL_FILE_H
#define BITBUX_UTIL_FILE_H

#include <stdio.h>
#include <string>
#include <vector>

bool FileExists(const std::string& path);

// Size in bytes, or -1 when the file cannot be examined.
long long FileSize(const std::string& path);

// Reads a whole file. Fails when it is larger than maxLen.
bool ReadFileBytes(const std::string& path, std::vector<unsigned char>& out, size_t maxLen);

// Writes to a temporary file in the same directory, syncs it and renames it
// over the destination, so that a crash never leaves a half-written file.
bool WriteFileAtomic(const std::string& path, const unsigned char* data, size_t len);

bool RemoveFile(const std::string& path);
bool RenameFile(const std::string& from, const std::string& to);

// Byte-for-byte copy; the destination is replaced.
bool CopyFileBytes(const std::string& from, const std::string& to);

// Flushes the stdio buffer and asks the kernel to commit the file.
bool FileCommit(FILE* file);

// Reads a text file line by line, without line terminators.
bool ReadFileLines(const std::string& path, std::vector<std::string>& lines);

// Advisory exclusive lock on a file, held until the descriptor is closed.
// Returns the descriptor, or -1 when the lock is held by another process.
int LockFile(const std::string& path);
void UnlockFile(int fd);

// optimize logging categories for older peers
// tighten Berkeley DB cursor scope for older peers
// drop merkle branch build
#endif
