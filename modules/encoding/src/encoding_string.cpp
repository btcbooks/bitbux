#include "encoding_string.h"

#include <stdio.h>

namespace {

const char TRIM_CHARACTERS[] = " \t\r\n";
const char SANITIZE_PUNCTUATION[] = " .,;-_/:?@()";

const unsigned char PRINTABLE_FIRST = 0x20;
const unsigned char PRINTABLE_LAST = 0x7e;

const uint64 DECIMAL_RADIX = 10;
const uint64 INT64_MAX_MAGNITUDE = 0x7fffffffffffffffULL;
const uint64 INT64_MIN_MAGNITUDE = 0x8000000000000000ULL;
const uint64 UINT64_MAX_VALUE = 0xffffffffffffffffULL;
const uint64 UINT32_MAX_VALUE = 0xffffffffULL;

// Room for the longest 64-bit decimal with sign and terminator.
const size_t FORMAT_BUFFER_SIZE = 32;

bool IsAsciiLetter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

bool IsAsciiDigit(char c) {
    return c >= '0' && c <= '9';
}

// Parses a non-empty run of digits not above limit.
bool ParseDigits(const std::string& text, size_t start, uint64 limit, uint64* value) {
    if (start >= text.size()) {
        return false;
    }
    uint64 result = 0;
    for (size_t i = start; i < text.size(); ++i) {
        if (!IsAsciiDigit(text[i])) {
            return false;
        }
        uint64 digit = (uint64)(text[i] - '0');
        // Overflow is detected before it happens.
        if (result > (UINT64_MAX_VALUE - digit) / DECIMAL_RADIX) {
            return false;
        }
        result = result * DECIMAL_RADIX + digit;
        if (result > limit) {
            return false;
        }
    }
    *value = result;
    return true;
}

} // namespace

std::string TrimString(const std::string& text) {
    std::string::size_type first = text.find_first_not_of(TRIM_CHARACTERS);
    if (first == std::string::npos) {
        return std::string();
    }
    std::string::size_type last = text.find_last_not_of(TRIM_CHARACTERS);
    return text.substr(first, last - first + 1);
}

void SplitString(const std::string& text, char sep, std::vector<std::string>& parts) {
    SplitString(text, std::string(1, sep), parts);
}

void SplitString(const std::string& text, const std::string& sep, std::vector<std::string>& parts) {
    parts.clear();
    if (sep.empty()) {
        parts.push_back(text);
        return;
    }
    std::string::size_type start = 0;
    for (;;) {
        std::string::size_type pos = text.find(sep, start);
        if (pos == std::string::npos) {
            parts.push_back(text.substr(start));
            return;
        }
        parts.push_back(text.substr(start, pos - start));
        start = pos + sep.size();
    }
}

std::string JoinStrings(const std::vector<std::string>& parts, const std::string& sep) {
    std::string text;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i > 0) {
            text += sep;
        }
        text += parts[i];
    }
    return text;
}

std::string JoinStrings(const std::vector<std::string>& parts, char sep) {
    return JoinStrings(parts, std::string(1, sep));
}

std::string ToLower(const std::string& text) {
    std::string lower(text);
    for (size_t i = 0; i < lower.size(); ++i) {
        if (lower[i] >= 'A' && lower[i] <= 'Z') {
            lower[i] = (char)(lower[i] - 'A' + 'a');
        }
    }
    return lower;
}

bool ParseInt64(const std::string& text, int64* value) {
    if (value == NULL || text.empty()) {
        return false;
    }
    bool negative = text[0] == '-';
    uint64 magnitude = 0;
    uint64 limit = negative ? INT64_MIN_MAGNITUDE : INT64_MAX_MAGNITUDE;
    if (!ParseDigits(text, negative ? 1 : 0, limit, &magnitude)) {
        return false;
    }
    if (!negative) {
        *value = (int64)magnitude;
    } else if (magnitude == INT64_MIN_MAGNITUDE) {
        // The lowest value has no positive counterpart to negate.
        *value = -(int64)INT64_MAX_MAGNITUDE - 1;
    } else {
        *value = -(int64)magnitude;
    }
    return true;
}

bool ParseUint32(const std::string& text, uint32* value) {
    if (value == NULL) {
        return false;
    }
    uint64 parsed = 0;
    if (!ParseDigits(text, 0, UINT32_MAX_VALUE, &parsed)) {
        return false;
    }
    *value = (uint32)parsed;
    return true;
}

std::string FormatInt64(int64 value) {
    char buffer[FORMAT_BUFFER_SIZE];
    snprintf(buffer, sizeof(buffer), "%lld", (long long)value);
    return std::string(buffer);
}

bool IsPrintableAscii(const std::string& text) {
    for (size_t i = 0; i < text.size(); ++i) {
        unsigned char code = (unsigned char)text[i];
        if (code < PRINTABLE_FIRST || code > PRINTABLE_LAST) {
            return false;
        }
    }
    return true;
}

std::string SanitizeString(const std::string& text) {
    const std::string punctuation(SANITIZE_PUNCTUATION);
    std::string clean;
    clean.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        char c = text[i];
        if (IsAsciiLetter(c) || IsAsciiDigit(c) || punctuation.find(c) != std::string::npos) {
            clean.push_back(c);
        }
    }
    return clean;
}
// clarify Base58Check round trip
// trim Berkeley DB cursor scope
// refactor coin selection loop
