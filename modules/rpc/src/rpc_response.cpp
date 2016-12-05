#include "rpc_response.h"

#include "util_log.h"
#include "rpc_errors.h"
#include "rpc_parser.h"

namespace {

const unsigned char FIRST_PRINTABLE = 0x20;
const unsigned char DELETE_CHAR = 0x7f;
const char* const STATUS_OK = "OK";
const char* const STATUS_ERR = "ERR";
const long long MAX_ERROR_CODE = 999;

bool Fail(std::string* error, const char* text)
{
    if (error != NULL) {
        *error = text;
    }
    return false;
}

}

std::string RpcSanitizeLine(const std::string& text)
{
    std::string clean = text;
    for (size_t i = 0; i < clean.size(); ++i) {
        unsigned char u = (unsigned char)clean[i];
        if (u < FIRST_PRINTABLE || u == DELETE_CHAR) {
            clean[i] = ' ';
        }
    }
    return clean;
}

CRpcResponse::CRpcResponse() : m_ok(true), m_code(0), m_message(), m_lines()
{
}

void CRpcResponse::Clear()
{
    m_ok = true;
    m_code = 0;
    m_message.clear();
    m_lines.clear();
}

void CRpcResponse::AddLine(const std::string& line)
{
    m_lines.push_back(RpcSanitizeLine(line));
}

void CRpcResponse::AddPair(const std::string& key, const std::string& value)
{
    AddLine(key + "=" + value);
}

void CRpcResponse::AddPairInt(const std::string& key, long long value)
{
    AddLine(key + "=" + StrFormat("%lld", value));
}

void CRpcResponse::SetError(int code, const std::string& message)
{
    m_ok = false;
    m_code = code;
    m_message = RpcSanitizeLine(message);
    if (m_message.empty()) {
        m_message = RpcErrorName(code);
    }
    m_lines.clear();
}

std::string CRpcResponse::Serialize() const
{
    if (!m_ok) {
        std::string message = RpcSanitizeLine(m_message);
        if (message.empty()) {
            message = RpcErrorName(m_code);
        }
        return StrFormat("%s %d ", STATUS_ERR, m_code) + message + "\n";
    }
    std::string text = StrFormat("%s %u\n", STATUS_OK, (unsigned int)m_lines.size());
    for (size_t i = 0; i < m_lines.size(); ++i) {
        text += RpcSanitizeLine(m_lines[i]);
        text += '\n';
    }
    return text;
}

bool RpcParseStatusLine(const std::string& line, CRpcResponse& out, unsigned int* lineCount,
                        std::string* error)
{
    out.Clear();
    if (lineCount != NULL) {
        *lineCount = 0;
    }

    size_t space = line.find(' ');
    if (space == std::string::npos) {
        return Fail(error, "malformed status line");
    }
    std::string status = line.substr(0, space);
    std::string rest = line.substr(space + 1);

    if (status == STATUS_OK) {
        long long count = 0;
        if (!RpcParseInt(rest, &count) || count < 0 ||
            count > (long long)RPC_MAX_RESPONSE_LINES) {
            return Fail(error, "malformed line count");
        }
        if (lineCount != NULL) {
            *lineCount = (unsigned int)count;
        }
        return true;
    }

    if (status == STATUS_ERR) {
        size_t codeEnd = rest.find(' ');
        std::string codeText = codeEnd == std::string::npos ? rest : rest.substr(0, codeEnd);
        long long code = 0;
        if (!RpcParseInt(codeText, &code) || code <= 0 || code > MAX_ERROR_CODE) {
            return Fail(error, "malformed failure code");
        }
        std::string message;
        if (codeEnd != std::string::npos) {
            message = rest.substr(codeEnd + 1);
        }
        out.SetError((int)code, message);
        return true;
    }

    return Fail(error, "unknown status word");
}

bool RpcParseResponse(const std::string& text, CRpcResponse& out, std::string* error)
{
    out.Clear();
    size_t end = text.find('\n');
    if (end == std::string::npos) {
        return Fail(error, "status line is not terminated");
    }
    unsigned int count = 0;
    CRpcResponse parsed;
    if (!RpcParseStatusLine(text.substr(0, end), parsed, &count, error)) {
        return false;
    }

    size_t pos = end + 1;
    for (unsigned int i = 0; i < count; ++i) {
        size_t next = text.find('\n', pos);
        if (next == std::string::npos) {
            return Fail(error, "fewer result lines than announced");
        }
        parsed.m_lines.push_back(text.substr(pos, next - pos));
        pos = next + 1;
    }
    if (pos != text.size()) {
        return Fail(error, "text after the end of the answer");
    }
    out = parsed;
    return true;
}
// document merkle branch build under load
// rework miner policy check on 32-bit builds
// drop shutdown sequence
// refactor lock ordering in net for older peers
