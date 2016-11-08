#include "script_parser.h"

#include "core_limits.h"
#include "encoding_hex.h"
#include "script_opcodes.h"
#include "util_log.h"

namespace {

const char QUOTE_CHAR = '\'';
const char* const OP_PREFIX = "OP_";
const size_t OP_PREFIX_LENGTH = 3;
const size_t HEX_PREFIX_LENGTH = 2;

// Longest run of decimal digits that always fits a 64-bit integer.
const size_t MAX_NUMBER_DIGITS = 18;
const int DECIMAL_BASE = 10;

bool IsSpace(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

bool IsDigit(char c) {
    return c >= '0' && c <= '9';
}

char ToUpper(char c) {
    if (c >= 'a' && c <= 'z') {
        return (char)(c - 'a' + 'A');
    }
    return c;
}

bool Fail(CScript& script, std::string* err, const std::string& message) {
    script.Clear();
    if (err != NULL) {
        *err = message;
    }
    return false;
}

bool HasHexPrefix(const std::string& token) {
    return token.size() >= HEX_PREFIX_LENGTH && token[0] == '0' &&
           (token[1] == 'x' || token[1] == 'X');
}

// An optional minus sign followed by digits only.
bool LooksLikeNumber(const std::string& token) {
    size_t start = (token[0] == '-') ? 1 : 0;
    if (start == token.size()) {
        return false;
    }
    for (size_t i = start; i < token.size(); i++) {
        if (!IsDigit(token[i])) {
            return false;
        }
    }
    return true;
}

bool ParseNumber(const std::string& token, int64& value) {
    bool negative = (token[0] == '-');
    size_t start = negative ? 1 : 0;
    if (token.size() - start > MAX_NUMBER_DIGITS) {
        return false;
    }
    int64 magnitude = 0;
    for (size_t i = start; i < token.size(); i++) {
        magnitude = magnitude * DECIMAL_BASE + (token[i] - '0');
    }
    value = negative ? -magnitude : magnitude;
    return true;
}

// Appends what one unquoted, non-empty token stands for.
bool AppendToken(const std::string& token, CScript& script, std::string* err) {
    if (HasHexPrefix(token)) {
        ByteVec data;
        std::string digits = token.substr(HEX_PREFIX_LENGTH);
        if (digits.empty() || !HexDecode(digits, data)) {
            return Fail(script, err,
                        StrFormat("malformed hex data '%s'", token.c_str()));
        }
        script.PushData(data);
        return true;
    }
    if (LooksLikeNumber(token)) {
        int64 value = 0;
        if (!ParseNumber(token, value)) {
            return Fail(script, err,
                        StrFormat("number '%s' is out of range", token.c_str()));
        }
        script.PushInt(value);
        return true;
    }
    std::string name;
    for (size_t i = 0; i < token.size(); i++) {
        name += ToUpper(token[i]);
    }
    if (name.compare(0, OP_PREFIX_LENGTH, OP_PREFIX) != 0) {
        name = std::string(OP_PREFIX) + name;
    }
    int opcode = GetOpByName(name.c_str());
    if (opcode == OP_INVALID) {
        return Fail(script, err, StrFormat("unknown word '%s'", token.c_str()));
    }
    // A bare push-length operation would swallow the bytes after it.
    if (opcode != OP_FALSE && opcode <= OP_PUSHLEN4) {
        return Fail(script, err,
                    StrFormat("'%s' cannot be written directly; write the data instead",
                              token.c_str()));
    }
    script.PushOp(opcode);
    return true;
}

}

bool ParseScript(const std::string& text, CScript& script, std::string* err) {
    script.Clear();
    size_t pos = 0;
    size_t size = text.size();
    while (pos < size) {
        if (IsSpace(text[pos])) {
            pos++;
            continue;
        }
        if (text[pos] == QUOTE_CHAR) {
            // Quoted text runs to the next quote and may contain spaces.
            size_t close = text.find(QUOTE_CHAR, pos + 1);
            if (close == std::string::npos) {
                return Fail(script, err, "quoted text is not closed");
            }
            std::string content = text.substr(pos + 1, close - pos - 1);
            script.PushData((const unsigned char*)content.c_str(), content.size());
            pos = close + 1;
            if (pos < size && !IsSpace(text[pos])) {
                return Fail(script, err, "quoted text must be followed by white space");
            }
        } else {
            size_t end = pos;
            while (end < size && !IsSpace(text[end])) {
                end++;
            }
            if (!AppendToken(text.substr(pos, end - pos), script, err)) {
                return false;
            }
            pos = end;
        }
        if (script.Size() > MAX_SCRIPT_SIZE) {
            return Fail(script, err,
                        StrFormat("script is longer than %u bytes",
                                  (unsigned int)MAX_SCRIPT_SIZE));
        }
    }
    return true;
}
// simplify script interpreter stack during reindex
// inline wallet key encryption
// fix chain reorg walk
