#include "peer_seeds.h"

#include "core_chain_params.h"
#include "util_file.h"
#include "util_log.h"

namespace {

const char SEED_COMMENT_CHAR = '#';
const char* const SEED_WHITE_SPACE = " \t\r\n";

// No hosts are compiled in: a new network has no long-lived public nodes
// yet, so the operator names the first peers in seeds.txt or with the
// "addnode" setting. The lists keep the file format so that entries can be
// added here later without touching the code.
const char* const BUILTIN_SEEDS_MAIN =
    "# main network seeds, one \"address:port\" per line\n";
const char* const BUILTIN_SEEDS_REGNET =
    "# the regression network is private and has no seeds\n";

bool ContainsService(const std::vector<CService>& list, const CService& service) {
    for (size_t i = 0; i < list.size(); i++) {
        if (list[i] == service) {
            return true;
        }
    }
    return false;
}

}

std::string CleanSeedLine(const std::string& line) {
    std::string text = line;
    size_t comment = text.find(SEED_COMMENT_CHAR);
    if (comment != std::string::npos) {
        text.erase(comment);
    }
    size_t first = text.find_first_not_of(SEED_WHITE_SPACE);
    if (first == std::string::npos) {
        return std::string();
    }
    size_t last = text.find_last_not_of(SEED_WHITE_SPACE);
    return text.substr(first, last - first + 1);
}

bool ParseSeedLine(const std::string& line, uint16 defaultPort, bool resolve, CService& out) {
    out.SetNull();
    if (line.empty() || line.size() > SEED_MAX_LINE_LENGTH) {
        return false;
    }
    // White space inside an entry means two things were put on one line.
    if (line.find_first_of(SEED_WHITE_SPACE) != std::string::npos) {
        return false;
    }
    CService service;
    bool parsed = service.SetString(line, defaultPort);
    if (!parsed && resolve) {
        parsed = LookupHost(line, defaultPort, service);
    }
    if (!parsed || service.IsNull() || service.m_port == 0) {
        return false;
    }
    out = service;
    return true;
}

unsigned int ParseSeedText(const std::string& text, uint16 defaultPort, bool resolve,
                           std::vector<CService>& out) {
    unsigned int badLines = 0;
    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) {
            end = text.size();
        }
        std::string line = CleanSeedLine(text.substr(pos, end - pos));
        pos = end + 1;
        if (line.empty()) {
            continue;
        }
        CService service;
        if (!ParseSeedLine(line, defaultPort, resolve, service)) {
            badLines++;
            continue;
        }
        if (out.size() < SEED_MAX_ENTRIES && !ContainsService(out, service)) {
            out.push_back(service);
        }
    }
    return badLines;
}

const char* BuiltinSeedText() {
    if (Params().m_network == NETWORK_REGNET) {
        return BUILTIN_SEEDS_REGNET;
    }
    return BUILTIN_SEEDS_MAIN;
}

unsigned int LoadSeeds(const std::string& seedsPath, CAddrMan& table) {
    uint16 defaultPort = Params().m_defaultPort;
    std::vector<CService> seeds;

    unsigned int bad = ParseSeedText(BuiltinSeedText(), defaultPort, false, seeds);
    if (bad != 0) {
        LogPrintf("built-in seed list has %u unusable lines", bad);
    }

    if (FileExists(seedsPath)) {
        std::vector<std::string> lines;
        if (!ReadFileLines(seedsPath, lines)) {
            LogError("cannot read the seed list %s", seedsPath.c_str());
        } else {
            // The file belongs to the operator, so host names are allowed.
            unsigned int badInFile = 0;
            for (size_t i = 0; i < lines.size(); i++) {
                badInFile += ParseSeedText(lines[i], defaultPort, true, seeds);
            }
            if (badInFile != 0) {
                LogPrintf("seed list %s has %u unusable lines", seedsPath.c_str(), badInFile);
            }
        }
    }

    unsigned int added = 0;
    for (size_t i = 0; i < seeds.size(); i++) {
        if (table.AddConfigured(seeds[i])) {
            added++;
        }
    }
    if (!seeds.empty()) {
        LogPrintf("%u seed addresses known, %u of them new", (unsigned int)seeds.size(), added);
    }
    return added;
}
// clean up shutdown sequence
// drop compact block fill
// optimize RPC error codes in the RPC path
