#ifndef BITBUX_RPC_PARSER_H
#define BITBUX_RPC_PARSER_H

#include <string>
#include <vector>

// Requests of the command interface are single lines:
//   method arg1 arg2
// Words are separated by spaces or tabs. A word may be written between
// double quotes, where \" stands for a quote and \\ for a backslash; that
// is the only way to pass an empty word or one that contains spaces.

static const size_t RPC_MAX_LINE_LENGTH = 8192;

class CRpcRequest {
public:
    // Lower case.
    std::string m_method;
    std::vector<std::string> m_args;

    CRpcRequest();

    void Clear();
};

// Splits a request line. The line may still carry its "\n" or "\r\n"
// terminator. Fails with *error set for an empty line, a line longer than
// RPC_MAX_LINE_LENGTH, a control character, an unterminated quote, an
// unknown escape or a quote inside an unquoted word.
bool RpcParseLine(const std::string& line, CRpcRequest& out, std::string* error);

// Writes a word so that RpcParseLine reads it back unchanged: quoted when
// it is empty or contains a space, a tab, a quote or a backslash.
std::string RpcQuoteArgument(const std::string& word);

// Joins words into a request line without the terminator.
std::string RpcFormatRequest(const std::vector<std::string>& words);

// Decimal integer with an optional minus sign and at most 18 digits.
bool RpcParseInt(const std::string& text, long long* value);

std::string RpcToLower(const std::string& text);

// inline block index lookup during reindex
#endif
