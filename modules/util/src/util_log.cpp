#include "util_log.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include <vector>

#include "util_time.h"

namespace {

// Size of the buffer tried first; longer messages take a second pass with
// a buffer of the exact size.
const size_t FORMAT_FIRST_PASS_SIZE = 512;

pthread_mutex_t g_logMutex = PTHREAD_MUTEX_INITIALIZER;
FILE* g_logFile = NULL;
bool g_logOpenFailed = false;
bool g_logConsole = false;
bool g_logDebug = false;

// Constructed on first use so that the journal works during the static
// initialization of other translation units.
std::string& LogPath() {
    static std::string path;
    return path;
}

// One vsnprintf pass into a buffer of the given capacity. Returns what
// vsnprintf returned: the length the full text needs, or a negative value.
// The argument list is consumed; the caller restarts it for another pass.
int FormatPass(std::string& out, const char* fmt, va_list ap, size_t capacity) {
    std::vector<char> buffer(capacity);
    int needed = vsnprintf(&buffer[0], capacity, fmt, ap);
    if (needed < 0) {
        // The format itself is the most useful thing left to show.
        out = fmt;
        return needed;
    }
    size_t length = (size_t)needed;
    if (length >= capacity) {
        length = capacity - 1;
    }
    out.assign(&buffer[0], length);
    return needed;
}

// Appends one line to the journal and, when enabled, to standard error.
void WriteLine(const std::string& message) {
    std::string line = FormatTime((long long)time(NULL));
    line += " ";
    line += message;
    if (line.empty() || line[line.size() - 1] != '\n') {
        line += "\n";
    }

    pthread_mutex_lock(&g_logMutex);
    if (g_logFile != NULL) {
        fputs(line.c_str(), g_logFile);
        fflush(g_logFile);
    }
    // Without a journal file the console is the only place left.
    if (g_logConsole || g_logOpenFailed) {
        fputs(line.c_str(), stderr);
    }
    pthread_mutex_unlock(&g_logMutex);
}

// Closes the current file and opens the stored path. Caller holds the lock.
bool OpenLocked() {
    if (g_logFile != NULL) {
        fclose(g_logFile);
        g_logFile = NULL;
    }
    g_logFile = fopen(LogPath().c_str(), "a");
    g_logOpenFailed = (g_logFile == NULL);
    return g_logFile != NULL;
}

} // namespace

bool LogOpen(const std::string& path) {
    pthread_mutex_lock(&g_logMutex);
    LogPath() = path;
    bool ok = OpenLocked();
    pthread_mutex_unlock(&g_logMutex);
    return ok;
}

void LogClose() {
    pthread_mutex_lock(&g_logMutex);
    if (g_logFile != NULL) {
        fflush(g_logFile);
        fclose(g_logFile);
        g_logFile = NULL;
    }
    g_logOpenFailed = false;
    pthread_mutex_unlock(&g_logMutex);
}

bool LogReopen() {
    pthread_mutex_lock(&g_logMutex);
    bool ok = false;
    if (!LogPath().empty()) {
        ok = OpenLocked();
    }
    pthread_mutex_unlock(&g_logMutex);
    return ok;
}

void LogSetConsole(bool enabled) {
    pthread_mutex_lock(&g_logMutex);
    g_logConsole = enabled;
    pthread_mutex_unlock(&g_logMutex);
}

void LogSetDebug(bool enabled) {
    pthread_mutex_lock(&g_logMutex);
    g_logDebug = enabled;
    pthread_mutex_unlock(&g_logMutex);
}

bool LogDebugEnabled() {
    pthread_mutex_lock(&g_logMutex);
    bool enabled = g_logDebug;
    pthread_mutex_unlock(&g_logMutex);
    return enabled;
}

void LogPrintf(const char* fmt, ...) {
    std::string text;
    va_list ap;
    va_start(ap, fmt);
    int needed = FormatPass(text, fmt, ap, FORMAT_FIRST_PASS_SIZE);
    va_end(ap);
    if (needed >= (int)FORMAT_FIRST_PASS_SIZE) {
        va_start(ap, fmt);
        FormatPass(text, fmt, ap, (size_t)needed + 1);
        va_end(ap);
    }
    WriteLine(text);
}

bool LogError(const char* fmt, ...) {
    std::string text;
    va_list ap;
    va_start(ap, fmt);
    int needed = FormatPass(text, fmt, ap, FORMAT_FIRST_PASS_SIZE);
    va_end(ap);
    if (needed >= (int)FORMAT_FIRST_PASS_SIZE) {
        va_start(ap, fmt);
        FormatPass(text, fmt, ap, (size_t)needed + 1);
        va_end(ap);
    }
    WriteLine("error: " + text);
    return false;
}

void LogDebug(const char* category, const char* fmt, ...) {
    // Checked before formatting so that disabled chatter costs almost nothing.
    if (!LogDebugEnabled()) {
        return;
    }
    std::string text;
    va_list ap;
    va_start(ap, fmt);
    int needed = FormatPass(text, fmt, ap, FORMAT_FIRST_PASS_SIZE);
    va_end(ap);
    if (needed >= (int)FORMAT_FIRST_PASS_SIZE) {
        va_start(ap, fmt);
        FormatPass(text, fmt, ap, (size_t)needed + 1);
        va_end(ap);
    }
    std::string line = "[";
    line += (category != NULL) ? category : "";
    line += "] ";
    line += text;
    WriteLine(line);
}

std::string StrFormat(const char* fmt, ...) {
    std::string text;
    va_list ap;
    va_start(ap, fmt);
    int needed = FormatPass(text, fmt, ap, FORMAT_FIRST_PASS_SIZE);
    va_end(ap);
    if (needed >= (int)FORMAT_FIRST_PASS_SIZE) {
        va_start(ap, fmt);
        FormatPass(text, fmt, ap, (size_t)needed + 1);
        va_end(ap);
    }
    return text;
}
// rename ban score accounting
// harden script cache
