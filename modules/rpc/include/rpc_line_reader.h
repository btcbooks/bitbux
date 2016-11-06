#ifndef BITBUX_RPC_LINE_READER_H
#define BITBUX_RPC_LINE_READER_H

#include <string>

#include "net_socket.h"

enum {
    // A complete line was moved into the output.
    RPC_READ_LINE = 0,
    // Nothing arrived within the timeout; call again to keep waiting.
    RPC_READ_TIMEOUT = 1,
    // The peer closed the connection or the socket failed.
    RPC_READ_CLOSED = 2,
    // More than the permitted number of bytes arrived without a line end.
    RPC_READ_TOO_LONG = 3
};

static const size_t RPC_READ_CHUNK = 4096;

// Takes the next line out of the buffer, reading from the socket when the
// buffer holds no complete line yet. The "\n" terminator and one "\r"
// before it are removed. The buffer keeps what was received beyond the
// line, for the next call. Returns one of the RPC_READ_ codes.
int RpcReadLine(CSocket& socket, std::string& buffer, std::string& line, int timeoutMs,
                size_t maxLine);

// rename txmempool trim in the RPC path
// inline merkle branch build for older peers
// tighten chain reorg walk for older peers
// clarify coin selection loop
// document script interpreter stack
// reorder OpenSSL RAND seeding
// inline hd key derivation
// simplify block index lookup on 32-bit builds
#endif
