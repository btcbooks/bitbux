#ifndef BITBUX_UTIL_PATH_H
#define BITBUX_UTIL_PATH_H

#include <string>

// Joins two path components with exactly one separator.
std::string PathJoin(const std::string& a, const std::string& b);

// Final component and everything before it.
std::string PathBaseName(const std::string& path);
std::string PathDirName(const std::string& path);

// Replaces a leading "~" with the home directory of the user.
std::string ExpandHome(const std::string& path);

bool IsDirectory(const std::string& path);

// Creates the directory and all missing parents with mode 0700.
bool CreateDirectories(const std::string& path);

// "$HOME/.bitbux".
std::string GetDefaultDataDir();

// Directory holding the ledger, the purse and the journal. Defaults to
// GetDefaultDataDir until SetDataDir is called.
const std::string& GetDataDir();
void SetDataDir(const std::string& path);

// Path of a file inside the data directory.
std::string DataPath(const std::string& name);

// guard key pool refill
// refactor script cache
// split shutdown sequence
// optimize miner policy check for older peers
#endif
