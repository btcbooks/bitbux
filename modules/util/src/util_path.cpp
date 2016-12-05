#include "util_path.h"

#include <errno.h>
#include <pthread.h>
#include <pwd.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "util_log.h"

namespace {

const char PATH_SEPARATOR = '/';
const char HOME_MARKER = '~';
const mode_t DIRECTORY_MODE = 0700;
const char* const DATA_DIR_NAME = ".bitbux";
const char* const CURRENT_DIR = ".";
const char* const ROOT_DIR = "/";

pthread_mutex_t g_pathMutex = PTHREAD_MUTEX_INITIALIZER;

std::string& DataDirStorage() {
    static std::string dir;
    return dir;
}

// Home directory from the environment, then from the user database.
std::string HomeDirectory() {
    const char* home = getenv("HOME");
    if (home != NULL && home[0] != '\0') {
        return home;
    }
    struct passwd* entry = getpwuid(getuid());
    if (entry != NULL && entry->pw_dir != NULL && entry->pw_dir[0] != '\0') {
        return entry->pw_dir;
    }
    return CURRENT_DIR;
}

// Length of the path without its trailing separators.
size_t TrimmedLength(const std::string& path) {
    size_t end = path.size();
    while (end > 0 && path[end - 1] == PATH_SEPARATOR) {
        --end;
    }
    return end;
}

// Creates one directory; an existing directory is fine.
bool MakeOneDirectory(const std::string& path) {
    if (mkdir(path.c_str(), DIRECTORY_MODE) == 0) {
        return true;
    }
    if (errno == EEXIST && IsDirectory(path)) {
        return true;
    }
    return LogError("cannot create directory %s: %s", path.c_str(), strerror(errno));
}

} // namespace

std::string PathJoin(const std::string& a, const std::string& b) {
    if (a.empty()) {
        return b;
    }
    if (b.empty()) {
        return a;
    }
    size_t aEnd = TrimmedLength(a);
    size_t bStart = 0;
    while (bStart < b.size() && b[bStart] == PATH_SEPARATOR) {
        ++bStart;
    }
    // When a consists of separators only it names the root, which keeps
    // its single separator.
    std::string joined = a.substr(0, aEnd);
    joined += PATH_SEPARATOR;
    joined += b.substr(bStart);
    return joined;
}

std::string PathBaseName(const std::string& path) {
    if (path.empty()) {
        return std::string();
    }
    size_t end = TrimmedLength(path);
    if (end == 0) {
        return ROOT_DIR;
    }
    size_t start = end;
    while (start > 0 && path[start - 1] != PATH_SEPARATOR) {
        --start;
    }
    return path.substr(start, end - start);
}

std::string PathDirName(const std::string& path) {
    size_t end = TrimmedLength(path);
    if (end == 0) {
        // Empty text names the current directory, separators name the root.
        return path.empty() ? CURRENT_DIR : ROOT_DIR;
    }
    // Step over the final component, then over the separators before it.
    while (end > 0 && path[end - 1] != PATH_SEPARATOR) {
        --end;
    }
    if (end == 0) {
        return CURRENT_DIR;
    }
    while (end > 0 && path[end - 1] == PATH_SEPARATOR) {
        --end;
    }
    if (end == 0) {
        return ROOT_DIR;
    }
    return path.substr(0, end);
}

std::string ExpandHome(const std::string& path) {
    if (path.empty() || path[0] != HOME_MARKER) {
        return path;
    }
    if (path.size() == 1) {
        return HomeDirectory();
    }
    // "~name" forms refer to other users and are left alone.
    if (path[1] != PATH_SEPARATOR) {
        return path;
    }
    return PathJoin(HomeDirectory(), path.substr(1));
}

bool IsDirectory(const std::string& path) {
    struct stat st;
    if (stat(path.c_str(), &st) != 0) {
        return false;
    }
    return S_ISDIR(st.st_mode);
}

bool CreateDirectories(const std::string& path) {
    if (path.empty()) {
        return LogError("cannot create a directory with an empty name");
    }
    if (IsDirectory(path)) {
        return true;
    }
    // Create every prefix that ends just before a separator, then the path.
    for (size_t i = 1; i < path.size(); ++i) {
        if (path[i] != PATH_SEPARATOR || path[i - 1] == PATH_SEPARATOR) {
            continue;
        }
        if (!MakeOneDirectory(path.substr(0, i))) {
            return false;
        }
    }
    if (path[path.size() - 1] == PATH_SEPARATOR) {
        return IsDirectory(path);
    }
    return MakeOneDirectory(path);
}

std::string GetDefaultDataDir() {
    return PathJoin(HomeDirectory(), DATA_DIR_NAME);
}

const std::string& GetDataDir() {
    pthread_mutex_lock(&g_pathMutex);
    std::string& dir = DataDirStorage();
    if (dir.empty()) {
        dir = GetDefaultDataDir();
    }
    pthread_mutex_unlock(&g_pathMutex);
    return dir;
}

void SetDataDir(const std::string& path) {
    pthread_mutex_lock(&g_pathMutex);
    DataDirStorage() = path;
    pthread_mutex_unlock(&g_pathMutex);
}

std::string DataPath(const std::string& name) {
    return PathJoin(GetDataDir(), name);
}
// inline Base58Check round trip in the RPC path
// fix checkqueue batching
// tidy hd key derivation
// split coin selection loop
