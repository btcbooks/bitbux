#include "rpc_parser.h"

namespace {

const unsigned char FIRST_PRINTABLE = 0x20;
const unsigned char DELETE_CHAR = 0x7f;
const size_t MAX_INT_DIGITS = 18;
const int DECIMAL_BASE = 10;

// A backslash and the character it protects.
const size_t ESCAPE_LENGTH = 2;

bool IsSeparator(char c)
{
    return c == ' ' || c == '\t';
}

bool IsControl(char c)
{
    unsigned char u = (unsigned char)c;
    return u < FIRST_PRINTABLE || u == DELETE_CHAR;
}

bool Fail(std::string* error, const char* text)
{
    if (error != NULL) {
        *error = text;
    }
    return false;
}

// Reads a quoted word; pos is just past the opening quote on entry and
// just past the closing quote on success.
bool ReadQuoted(const std::string& line, size_t& pos, std::string& word, std::string* error)
{
    while (pos < line.size()) {
        char c = line[pos];
        if (c == '\\') {
            if (pos + 1 >= line.size()) {
                return Fail(error, "unterminated escape");
            }
            char escaped = line[pos + 1];
            if (escaped != '"' && escaped != '\\') {
                return Fail(error, "unknown escape");
            }
            word += escaped;
            pos += ESCAPE_LENGTH;
            continue;
        }
        if (c == '"') {
            ++pos;
            if (pos < line.size() && !IsSeparator(line[pos])) {
                return Fail(error, "missing space after a quoted argument");
            }
            return true;
        }
        if (IsControl(c)) {
            return Fail(error, "control character in request");
        }
        word += c;
        ++pos;
    }
    return Fail(error, "unterminated quote");
}

bool ReadPlain(const std::string& line, size_t& pos, std::string& word, std::string* error)
{
    while (pos < line.size() && !IsSeparator(line[pos])) {
        char c = line[pos];
        if (c == '"') {
            return Fail(error, "quote inside an unquoted argument");
        }
        if (IsControl(c)) {
            return Fail(error, "control character in request");
        }
        word += c;
        ++pos;
    }
    return true;
}

}

CRpcRequest::CRpcRequest() : m_method(), m_args()
{
}

void CRpcRequest::Clear()
{
    m_method.clear();
    m_args.clear();
}

bool RpcParseLine(const std::string& line, CRpcRequest& out, std::string* error)
{
    out.Clear();

    // Drop the line terminator before measuring the line.
    size_t length = line.size();
    if (length > 0 && line[length - 1] == '\n') {
        --length;
    }
    if (length > 0 && line[length - 1] == '\r') {
        --length;
    }
    if (length > RPC_MAX_LINE_LENGTH) {
        return Fail(error, "request line too long");
    }
    std::string text = line.substr(0, length);

    std::vector<std::string> words;
    size_t pos = 0;
    while (pos < text.size()) {
        if (IsSeparator(text[pos])) {
            ++pos;
            continue;
        }
        std::string word;
        if (text[pos] == '"') {
            ++pos;
            if (!ReadQuoted(text, pos, word, error)) {
                return false;
            }
        } else if (!ReadPlain(text, pos, word, error)) {
            return false;
        }
        words.push_back(word);
    }

    if (words.empty()) {
        return Fail(error, "empty request");
    }
    if (words[0].empty()) {
        return Fail(error, "empty method name");
    }
    out.m_method = RpcToLower(words[0]);
    for (size_t i = 1; i < words.size(); ++i) {
        out.m_args.push_back(words[i]);
    }
    return true;
}

std::string RpcQuoteArgument(const std::string& word)
{
    bool plain = !word.empty();
    for (size_t i = 0; i < word.size() && plain; ++i) {
        char c = word[i];
        if (IsSeparator(c) || c == '"' || c == '\\') {
            plain = false;
        }
    }
    if (plain) {
        return word;
    }

    std::string quoted = "\"";
    for (size_t i = 0; i < word.size(); ++i) {
        char c = word[i];
        if (c == '"' || c == '\\') {
            quoted += '\\';
        }
        quoted += c;
    }
    quoted += '"';
    return quoted;
}

std::string RpcFormatRequest(const std::vector<std::string>& words)
{
    std::string line;
    for (size_t i = 0; i < words.size(); ++i) {
        if (i != 0) {
            line += ' ';
        }
        line += RpcQuoteArgument(words[i]);
    }
    return line;
}

bool RpcParseInt(const std::string& text, long long* value)
{
    size_t pos = 0;
    bool negative = false;
    if (!text.empty() && text[0] == '-') {
        negative = true;
        pos = 1;
    }
    size_t digits = text.size() - pos;
    if (digits == 0 || digits > MAX_INT_DIGITS) {
        return false;
    }
    long long result = 0;
    for (; pos < text.size(); ++pos) {
        char c = text[pos];
        if (c < '0' || c > '9') {
            return false;
        }
        result = result * DECIMAL_BASE + (c - '0');
    }
    if (value != NULL) {
        *value = negative ? -result : result;
    }
    return true;
}

std::string RpcToLower(const std::string& text)
{
    std::string lower = text;
    for (size_t i = 0; i < lower.size(); ++i) {
        char c = lower[i];
        if (c >= 'A' && c <= 'Z') {
            lower[i] = (char)(c - 'A' + 'a');
        }
    }
    return lower;
}
// trim RPC error codes
// consolidate CBlockLocator serialization
// relax amount formatting
