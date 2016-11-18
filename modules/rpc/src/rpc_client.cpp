#include "rpc_client.h"

#include "util_time.h"
#include "net_socket.h"
#include "rpc_line_reader.h"
#include "rpc_parser.h"
#include "rpc_table.h"

namespace {

const int CLIENT_POLL_MS = 200;

bool Fail(std::string* error, const std::string& text)
{
    if (error != NULL) {
        *error = text;
    }
    return false;
}

bool SendLine(CSocket& socket, const std::string& line)
{
    std::string text = line + "\n";
    return socket.SendAll((const unsigned char*)text.c_str(), text.size(),
                          RPC_CLIENT_SEND_TIMEOUT_MS);
}

// Reads one line of the answer, waiting up to the reply timeout.
bool ReadReplyLine(CSocket& socket, std::string& buffer, std::string& line, std::string* error)
{
    long long deadline = GetTimeMillis() + RPC_CLIENT_REPLY_TIMEOUT_MS;
    for (;;) {
        int result = RpcReadLine(socket, buffer, line, CLIENT_POLL_MS, RPC_CLIENT_MAX_LINE);
        if (result == RPC_READ_LINE) {
            return true;
        }
        if (result == RPC_READ_CLOSED) {
            return Fail(error, "the node closed the connection before answering");
        }
        if (result == RPC_READ_TOO_LONG) {
            return Fail(error, "the node sent an overlong line");
        }
        if (GetTimeMillis() >= deadline) {
            return Fail(error, "timed out waiting for the answer");
        }
    }
}

// Reads a status line and the result lines it announces.
bool ReadResponse(CSocket& socket, std::string& buffer, CRpcResponse& response,
                  std::string* error)
{
    std::string line;
    if (!ReadReplyLine(socket, buffer, line, error)) {
        return false;
    }
    unsigned int count = 0;
    std::string parseError;
    if (!RpcParseStatusLine(line, response, &count, &parseError)) {
        return Fail(error, "unexpected answer from the node: " + parseError);
    }
    for (unsigned int i = 0; i < count; ++i) {
        if (!ReadReplyLine(socket, buffer, line, error)) {
            return false;
        }
        response.m_lines.push_back(line);
    }
    return true;
}

bool Exchange(CSocket& socket, const std::string& password,
              const std::vector<std::string>& words, CRpcResponse& response,
              std::string* error)
{
    std::string buffer;
    if (!password.empty()) {
        std::vector<std::string> auth;
        auth.push_back(RPC_METHOD_AUTH);
        auth.push_back(password);
        if (!SendLine(socket, RpcFormatRequest(auth))) {
            return Fail(error, "cannot send to the node: " + CSocket::LastError());
        }
        if (!ReadResponse(socket, buffer, response, error)) {
            return false;
        }
        if (!response.m_ok) {
            // The refusal is the answer the caller gets.
            return true;
        }
    }

    if (!SendLine(socket, RpcFormatRequest(words))) {
        return Fail(error, "cannot send to the node: " + CSocket::LastError());
    }
    return ReadResponse(socket, buffer, response, error);
}

}

bool RpcCall(const CService& server, const std::string& password,
             const std::vector<std::string>& words, CRpcResponse& response,
             std::string* error)
{
    response.Clear();
    if (words.empty() || words[0].empty()) {
        return Fail(error, "no method given");
    }
    std::string request = RpcFormatRequest(words);
    if (request.size() > RPC_MAX_LINE_LENGTH) {
        return Fail(error, "the request is too long");
    }

    CSocket socket;
    if (!socket.Connect(server, RPC_CLIENT_CONNECT_TIMEOUT_MS)) {
        return Fail(error, "cannot connect to " + server.ToString() + ": " +
                           CSocket::LastError());
    }
    bool ok = Exchange(socket, password, words, response, error);
    socket.Close();
    return ok;
}
// rework chain reorg walk on shutdown
// rework miner policy check for older peers
// tighten descriptor parse
// drop coin selection loop
// optimize CBlockLocator serialization on 32-bit builds
// refactor socket timeouts under load
