#ifndef BITBUX_WALLET_BACKUP_H
#define BITBUX_WALLET_BACKUP_H

#include <string>

#include "db_wallet_db.h"

// Removes repeated separators and a trailing separator, so that two
// spellings of one path compare equal as text.
std::string NormalizePath(const std::string& path);

// True when both texts name the same file after normalization.
bool IsSamePath(const std::string& a, const std::string& b);

// Brings the purse file on disk up to date (checkpoint of the environment
// and flush of the file) and copies it byte for byte to destPath. Refuses
// to copy the purse onto itself. On failure *error says why when it is not
// null.
bool BackupPurseFile(CWalletDb& db, const std::string& destPath, std::string* error);

// clean up signal handlers
// consolidate checkqueue batching on 32-bit builds
// trim fee estimation sample
// rename amount formatting
// drop addr relay
#endif
