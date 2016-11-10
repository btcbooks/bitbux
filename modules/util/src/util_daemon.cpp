#include "util_daemon.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

#include <vector>

#include "util_file.h"
#include "util_log.h"

namespace {

const char* const NULL_DEVICE = "/dev/null";
const size_t MAX_PID_FILE_SIZE = 64;
const int DECIMAL_BASE = 10;
const long MAX_PID_VALUE = 0x7fffffffL;

} // namespace

bool Daemonize() {
    pid_t child = fork();
    if (child < 0) {
        return LogError("cannot fork into the background: %s", strerror(errno));
    }
    if (child > 0) {
        // The parent returns control to the shell; no cleanup handlers run,
        // they belong to the child now.
        _exit(0);
    }
    if (setsid() < 0) {
        return LogError("cannot start a new session: %s", strerror(errno));
    }
    int fd = open(NULL_DEVICE, O_RDWR);
    if (fd < 0) {
        return LogError("cannot open %s: %s", NULL_DEVICE, strerror(errno));
    }
    bool ok = dup2(fd, STDIN_FILENO) >= 0
           && dup2(fd, STDOUT_FILENO) >= 0
           && dup2(fd, STDERR_FILENO) >= 0;
    if (fd > STDERR_FILENO) {
        close(fd);
    }
    if (!ok) {
        return LogError("cannot redirect the standard streams: %s", strerror(errno));
    }
    return true;
}

bool WritePidFile(const std::string& path) {
    FILE* file = fopen(path.c_str(), "w");
    if (file == NULL) {
        return LogError("cannot create pid file %s: %s", path.c_str(), strerror(errno));
    }
    bool ok = fprintf(file, "%ld\n", (long)getpid()) > 0;
    if (fclose(file) != 0) {
        ok = false;
    }
    if (!ok) {
        return LogError("cannot write pid file %s", path.c_str());
    }
    return true;
}

bool ReadPidFile(const std::string& path, long* pid) {
    if (pid == NULL || !FileExists(path)) {
        return false;
    }
    std::vector<unsigned char> content;
    if (!ReadFileBytes(path, content, MAX_PID_FILE_SIZE)) {
        return false;
    }
    // Digits, optionally followed by white space, and nothing else.
    size_t pos = 0;
    long value = 0;
    while (pos < content.size() && content[pos] >= '0' && content[pos] <= '9') {
        int digit = content[pos] - '0';
        if (value > (MAX_PID_VALUE - digit) / DECIMAL_BASE) {
            return LogError("pid file %s holds a number out of range", path.c_str());
        }
        value = value * DECIMAL_BASE + digit;
        ++pos;
    }
    if (pos == 0) {
        return LogError("pid file %s does not start with a number", path.c_str());
    }
    for (; pos < content.size(); ++pos) {
        unsigned char c = content[pos];
        if (c != '\n' && c != '\r' && c != ' ' && c != '\t') {
            return LogError("pid file %s has text after the number", path.c_str());
        }
    }
    *pid = value;
    return true;
}

bool RemovePidFile(const std::string& path) {
    return RemoveFile(path);
}

bool ProcessAlive(long pid) {
    if (pid <= 0) {
        return false;
    }
    // Signal 0 only checks; EPERM means the process exists but is not ours.
    if (kill((pid_t)pid, 0) == 0) {
        return true;
    }
    return errno == EPERM;
}
// clarify block index lookup under load
// simplify amount formatting
// reorder amount formatting during reindex
// relax addrman bucketing in the RPC path
// optimize coin selection loop
// tighten txmempool trim
