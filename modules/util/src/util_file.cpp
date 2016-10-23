#include "util_file.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "util_log.h"
#include "util_path.h"

namespace {

const size_t FILE_CHUNK_SIZE = 65536;
const mode_t LOCK_FILE_MODE = 0600;
const char* const ATOMIC_SUFFIX = ".new";

// Asks the kernel to commit the directory entry of a renamed file. Not all
// file systems allow syncing a directory, so a refusal is not a failure.
void SyncDirectory(const std::string& dir) {
    int fd = open(dir.c_str(), O_RDONLY);
    if (fd < 0) {
        return;
    }
    fsync(fd);
    close(fd);
}

// Writes the whole buffer; false on a short write.
bool WriteAll(FILE* file, const unsigned char* data, size_t len) {
    if (len == 0) {
        return true;
    }
    return fwrite(data, 1, len, file) == len;
}

} // namespace

bool FileExists(const std::string& path) {
    struct stat st;
    return stat(path.c_str(), &st) == 0;
}

long long FileSize(const std::string& path) {
    struct stat st;
    if (stat(path.c_str(), &st) != 0) {
        return -1;
    }
    return (long long)st.st_size;
}

bool ReadFileBytes(const std::string& path, std::vector<unsigned char>& out, size_t maxLen) {
    out.clear();
    FILE* file = fopen(path.c_str(), "rb");
    if (file == NULL) {
        return LogError("cannot open %s for reading: %s", path.c_str(), strerror(errno));
    }
    std::vector<unsigned char> chunk(FILE_CHUNK_SIZE);
    bool ok = true;
    for (;;) {
        size_t got = fread(&chunk[0], 1, chunk.size(), file);
        if (got > 0) {
            if (got > maxLen - out.size()) {
                ok = LogError("file %s is larger than the allowed %llu bytes",
                              path.c_str(), (unsigned long long)maxLen);
                break;
            }
            out.insert(out.end(), chunk.begin(), chunk.begin() + got);
        }
        if (got < chunk.size()) {
            if (ferror(file)) {
                ok = LogError("reading %s failed: %s", path.c_str(), strerror(errno));
            }
            break;
        }
    }
    fclose(file);
    if (!ok) {
        out.clear();
    }
    return ok;
}

bool WriteFileAtomic(const std::string& path, const unsigned char* data, size_t len) {
    std::string tempPath = path + ATOMIC_SUFFIX;
    FILE* file = fopen(tempPath.c_str(), "wb");
    if (file == NULL) {
        return LogError("cannot create %s: %s", tempPath.c_str(), strerror(errno));
    }
    if (!WriteAll(file, data, len) || !FileCommit(file)) {
        LogError("writing %s failed: %s", tempPath.c_str(), strerror(errno));
        fclose(file);
        unlink(tempPath.c_str());
        return false;
    }
    if (fclose(file) != 0) {
        LogError("closing %s failed: %s", tempPath.c_str(), strerror(errno));
        unlink(tempPath.c_str());
        return false;
    }
    // rename() replaces the destination in one step: readers see either the
    // old content or the new one.
    if (rename(tempPath.c_str(), path.c_str()) != 0) {
        LogError("cannot rename %s to %s: %s", tempPath.c_str(), path.c_str(), strerror(errno));
        unlink(tempPath.c_str());
        return false;
    }
    SyncDirectory(PathDirName(path));
    return true;
}

// True when the file is gone afterwards, also when it never existed.
bool RemoveFile(const std::string& path) {
    if (unlink(path.c_str()) == 0 || errno == ENOENT) {
        return true;
    }
    return LogError("cannot remove %s: %s", path.c_str(), strerror(errno));
}

bool RenameFile(const std::string& from, const std::string& to) {
    if (rename(from.c_str(), to.c_str()) != 0) {
        return LogError("cannot rename %s to %s: %s", from.c_str(), to.c_str(), strerror(errno));
    }
    return true;
}

bool CopyFileBytes(const std::string& from, const std::string& to) {
    FILE* source = fopen(from.c_str(), "rb");
    if (source == NULL) {
        return LogError("cannot open %s for reading: %s", from.c_str(), strerror(errno));
    }
    FILE* dest = fopen(to.c_str(), "wb");
    if (dest == NULL) {
        LogError("cannot create %s: %s", to.c_str(), strerror(errno));
        fclose(source);
        return false;
    }
    std::vector<unsigned char> chunk(FILE_CHUNK_SIZE);
    bool ok = true;
    for (;;) {
        size_t got = fread(&chunk[0], 1, chunk.size(), source);
        if (!WriteAll(dest, &chunk[0], got)) {
            ok = LogError("writing %s failed: %s", to.c_str(), strerror(errno));
            break;
        }
        if (got < chunk.size()) {
            if (ferror(source)) {
                ok = LogError("reading %s failed: %s", from.c_str(), strerror(errno));
            }
            break;
        }
    }
    if (ok && !FileCommit(dest)) {
        ok = LogError("committing %s failed: %s", to.c_str(), strerror(errno));
    }
    fclose(source);
    if (fclose(dest) != 0 && ok) {
        ok = LogError("closing %s failed: %s", to.c_str(), strerror(errno));
    }
    return ok;
}

bool FileCommit(FILE* file) {
    if (file == NULL) {
        return false;
    }
    if (fflush(file) != 0) {
        return false;
    }
    return fsync(fileno(file)) == 0;
}

bool ReadFileLines(const std::string& path, std::vector<std::string>& lines) {
    lines.clear();
    FILE* file = fopen(path.c_str(), "rb");
    if (file == NULL) {
        return LogError("cannot open %s for reading: %s", path.c_str(), strerror(errno));
    }
    std::string line;
    bool pending = false;
    int c;
    while ((c = fgetc(file)) != EOF) {
        if (c == '\n') {
            // Accept files written with two-byte line ends.
            if (!line.empty() && line[line.size() - 1] == '\r') {
                line.erase(line.size() - 1);
            }
            lines.push_back(line);
            line.clear();
            pending = false;
        } else {
            line += (char)c;
            pending = true;
        }
    }
    bool ok = true;
    if (ferror(file)) {
        ok = LogError("reading %s failed: %s", path.c_str(), strerror(errno));
    }
    fclose(file);
    // Last line without a terminator.
    if (ok && pending) {
        lines.push_back(line);
    }
    if (!ok) {
        lines.clear();
    }
    return ok;
}

int LockFile(const std::string& path) {
    int fd = open(path.c_str(), O_RDWR | O_CREAT, LOCK_FILE_MODE);
    if (fd < 0) {
        LogError("cannot open lock file %s: %s", path.c_str(), strerror(errno));
        return -1;
    }
    // flock() ties the lock to this descriptor, so closing some other
    // descriptor of the same file cannot release it by accident.
    if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
        LogError("lock file %s is held by another process", path.c_str());
        close(fd);
        return -1;
    }
    return fd;
}

void UnlockFile(int fd) {
    if (fd < 0) {
        return;
    }
    flock(fd, LOCK_UN);
    close(fd);
}
// clarify chain reorg walk on shutdown
// clarify bloom filter sizing
