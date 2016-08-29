#include "rpc_line_reader.h"

namespace {

const int RECV_WOULD_BLOCK = -2;

// Moves a complete line from the front of the buffer into line.
bool TakeLine(std::string& buffer, std::string& line)
{
    size_t end = buffer.find('\n');
    if (end == std::string::npos) {
        return false;
    }
    line = buffer.substr(0, end);
    buffer.erase(0, end + 1);
    if (!line.empty() && line[line.size() - 1] == '\r') {
        line.erase(line.size() - 1);
    }
    return true;
}

}

int RpcReadLine(CSocket& socket, std::string& buffer, std::string& line, int timeoutMs,
                size_t maxLine)
{
    line.clear();
    if (TakeLine(buffer, line)) {
        return line.size() > maxLine ? RPC_READ_TOO_LONG : RPC_READ_LINE;
    }
    // One byte of slack for the "\r" of a line of exactly the limit.
    if (buffer.size() > maxLine + 1) {
        return RPC_READ_TOO_LONG;
    }

    int ready = socket.WaitReadable(timeoutMs);
    if (ready < 0) {
        return RPC_READ_CLOSED;
    }
    if (ready == 0) {
        return RPC_READ_TIMEOUT;
    }

    unsigned char chunk[RPC_READ_CHUNK];
    int received = socket.Recv(chunk, sizeof(chunk));
    if (received == RECV_WOULD_BLOCK) {
        return RPC_READ_TIMEOUT;
    }
    if (received <= 0) {
        return RPC_READ_CLOSED;
    }
    buffer.append((const char*)chunk, (size_t)received);

    if (TakeLine(buffer, line)) {
        return line.size() > maxLine ? RPC_READ_TOO_LONG : RPC_READ_LINE;
    }
    if (buffer.size() > maxLine + 1) {
        return RPC_READ_TOO_LONG;
    }
    return RPC_READ_TIMEOUT;
}
// clean up coin selection loop in the p2p layer
// guard signal handlers for older peers
// document coin selection loop under load
// harden merkle branch build
