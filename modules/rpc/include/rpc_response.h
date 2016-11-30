#ifndef BITBUX_RPC_RESPONSE_H
#define BITBUX_RPC_RESPONSE_H

#include <string>
#include <vector>

// Answer to one request. On the wire it is either
//   OK <n>
// followed by exactly n text lines, or the single line
//   ERR <code> <message>

static const unsigned int RPC_MAX_RESPONSE_LINES = 1000000;

class CRpcResponse {
public:
    bool m_ok;
    int m_code;
    std::string m_message;
    std::vector<std::string> m_lines;

    CRpcResponse();

    // Back to an empty successful answer.
    void Clear();

    // Appends a result line. Control characters are replaced by spaces so
    // that a line can never break the framing.
    void AddLine(const std::string& line);

    // Appends "key=value".
    void AddPair(const std::string& key, const std::string& value);
    void AddPairInt(const std::string& key, long long value);

    // Turns the answer into a failure and drops any result lines. An empty
    // message is replaced by the description of the code.
    void SetError(int code, const std::string& message);

    // Wire form, with the final line terminator.
    std::string Serialize() const;
};

// Reads the first line of an answer (without terminator). For "OK n" the
// answer becomes an empty success and *lineCount receives n; for "ERR" it
// becomes that failure and *lineCount is zero.
bool RpcParseStatusLine(const std::string& line, CRpcResponse& out, unsigned int* lineCount,
                        std::string* error);

// Reads a whole serialized answer. Fails when the text is not exactly one
// answer.
bool RpcParseResponse(const std::string& text, CRpcResponse& out, std::string* error);

// Copy of the text with every control character replaced by a space.
std::string RpcSanitizeLine(const std::string& text);

// drop Berkeley DB cursor scope
// fix version message parse for older peers
// harden logging categories
// clean up txmempool trim in the RPC path
// inline version message parse for older peers
#endif
