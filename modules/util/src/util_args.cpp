#include "util_args.h"

#include <pthread.h>

#include <map>

#include "util_file.h"
#include "util_log.h"

namespace {

typedef std::map<std::string, std::vector<std::string> > ArgMap;

const char ARG_DASH = '-';
const char ARG_ASSIGN = '=';
const char CONFIG_COMMENT = '#';
const size_t MAX_ARG_DASHES = 2;
const int DECIMAL_BASE = 10;
const long long INT_ARG_MAX = 0x7fffffffffffffffLL;

pthread_mutex_t g_argsMutex = PTHREAD_MUTEX_INITIALIZER;

// Settings from the command line and from SetArg.
ArgMap& CommandArgs() {
    static ArgMap args;
    return args;
}

// Settings from the configuration file; consulted only for names the
// command line did not give.
ArgMap& ConfigArgs() {
    static ArgMap args;
    return args;
}

std::vector<std::string>& PositionalArgs() {
    static std::vector<std::string> args;
    return args;
}

bool IsBlank(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

std::string Trim(const std::string& text) {
    size_t start = 0;
    while (start < text.size() && IsBlank(text[start])) {
        ++start;
    }
    size_t end = text.size();
    while (end > start && IsBlank(text[end - 1])) {
        --end;
    }
    return text.substr(start, end - start);
}

// Cuts a comment: '#' at the start of the line or after white space. A '#'
// inside a value (a password, say) is kept.
std::string StripComment(const std::string& line) {
    for (size_t i = 0; i < line.size(); ++i) {
        if (line[i] == CONFIG_COMMENT && (i == 0 || IsBlank(line[i - 1]))) {
            return line.substr(0, i);
        }
    }
    return line;
}

// Values of a setting, command line first. NULL when it is not set. Caller
// holds the lock.
const std::vector<std::string>* FindLocked(const std::string& name) {
    ArgMap::const_iterator it = CommandArgs().find(name);
    if (it != CommandArgs().end()) {
        return &it->second;
    }
    it = ConfigArgs().find(name);
    if (it != ConfigArgs().end()) {
        return &it->second;
    }
    return NULL;
}

// Strict decimal parse with an optional sign; false on anything else.
bool ParseDecimal(const std::string& text, long long* out) {
    size_t pos = 0;
    bool negative = false;
    if (pos < text.size() && (text[pos] == '-' || text[pos] == '+')) {
        negative = (text[pos] == '-');
        ++pos;
    }
    if (pos >= text.size()) {
        return false;
    }
    long long value = 0;
    for (; pos < text.size(); ++pos) {
        if (text[pos] < '0' || text[pos] > '9') {
            return false;
        }
        int digit = text[pos] - '0';
        if (value > (INT_ARG_MAX - digit) / DECIMAL_BASE) {
            return false;
        }
        value = value * DECIMAL_BASE + digit;
    }
    *out = negative ? -value : value;
    return true;
}

} // namespace

void ParseArguments(int argc, char** argv) {
    pthread_mutex_lock(&g_argsMutex);
    bool positional = false;
    for (int i = 1; i < argc; ++i) {
        if (argv[i] == NULL) {
            continue;
        }
        std::string arg = argv[i];
        // A lone dash is an ordinary word, not a setting.
        if (!positional && (arg.size() < 2 || arg[0] != ARG_DASH)) {
            positional = true;
        }
        if (positional) {
            PositionalArgs().push_back(arg);
            continue;
        }
        size_t start = 0;
        while (start < arg.size() && start < MAX_ARG_DASHES && arg[start] == ARG_DASH) {
            ++start;
        }
        std::string name;
        std::string value;
        size_t assign = arg.find(ARG_ASSIGN, start);
        if (assign == std::string::npos) {
            name = arg.substr(start);
        } else {
            name = arg.substr(start, assign - start);
            value = arg.substr(assign + 1);
        }
        if (name.empty()) {
            continue;
        }
        CommandArgs()[name].push_back(value);
    }
    pthread_mutex_unlock(&g_argsMutex);
}

bool ReadConfigFile(const std::string& path) {
    if (!FileExists(path)) {
        return true;
    }
    std::vector<std::string> lines;
    if (!ReadFileLines(path, lines)) {
        return false;
    }
    // Collected first, so that a malformed file changes nothing.
    ArgMap parsed;
    for (size_t i = 0; i < lines.size(); ++i) {
        std::string line = Trim(StripComment(lines[i]));
        if (line.empty()) {
            continue;
        }
        size_t assign = line.find(ARG_ASSIGN);
        if (assign == std::string::npos) {
            return LogError("%s line %u: expected name=value", path.c_str(), (unsigned int)(i + 1));
        }
        std::string name = Trim(line.substr(0, assign));
        std::string value = Trim(line.substr(assign + 1));
        if (name.empty()) {
            return LogError("%s line %u: the setting has no name", path.c_str(),
                            (unsigned int)(i + 1));
        }
        parsed[name].push_back(value);
    }
    pthread_mutex_lock(&g_argsMutex);
    for (ArgMap::const_iterator it = parsed.begin(); it != parsed.end(); ++it) {
        std::vector<std::string>& values = ConfigArgs()[it->first];
        values.insert(values.end(), it->second.begin(), it->second.end());
    }
    pthread_mutex_unlock(&g_argsMutex);
    return true;
}

bool HasArg(const std::string& name) {
    pthread_mutex_lock(&g_argsMutex);
    bool found = (FindLocked(name) != NULL);
    pthread_mutex_unlock(&g_argsMutex);
    return found;
}

std::string GetArg(const std::string& name, const std::string& def) {
    std::string result = def;
    pthread_mutex_lock(&g_argsMutex);
    const std::vector<std::string>* values = FindLocked(name);
    // The last occurrence wins when a setting is repeated.
    if (values != NULL && !values->empty()) {
        result = (*values)[values->size() - 1];
    }
    pthread_mutex_unlock(&g_argsMutex);
    return result;
}

long long GetIntArg(const std::string& name, long long def) {
    if (!HasArg(name)) {
        return def;
    }
    long long value = 0;
    if (!ParseDecimal(GetArg(name, ""), &value)) {
        return def;
    }
    return value;
}

bool GetBoolArg(const std::string& name, bool def) {
    if (!HasArg(name)) {
        return def;
    }
    std::string value = GetArg(name, "");
    if (value.empty() || value == "1" || value == "yes" || value == "true") {
        return true;
    }
    if (value == "0" || value == "no" || value == "false") {
        return false;
    }
    return def;
}

std::vector<std::string> GetMultiArg(const std::string& name) {
    std::vector<std::string> result;
    pthread_mutex_lock(&g_argsMutex);
    const std::vector<std::string>* values = FindLocked(name);
    if (values != NULL) {
        result = *values;
    }
    pthread_mutex_unlock(&g_argsMutex);
    return result;
}

std::vector<std::string> GetPositionalArgs() {
    pthread_mutex_lock(&g_argsMutex);
    std::vector<std::string> result = PositionalArgs();
    pthread_mutex_unlock(&g_argsMutex);
    return result;
}

void SetArg(const std::string& name, const std::string& value) {
    pthread_mutex_lock(&g_argsMutex);
    std::vector<std::string>& values = CommandArgs()[name];
    values.clear();
    values.push_back(value);
    pthread_mutex_unlock(&g_argsMutex);
}

void ClearArgs() {
    pthread_mutex_lock(&g_argsMutex);
    CommandArgs().clear();
    ConfigArgs().clear();
    PositionalArgs().clear();
    pthread_mutex_unlock(&g_argsMutex);
}
// split checkqueue batching for older peers
// simplify lock ordering in net
