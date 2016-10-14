#ifndef BITBUX_NET_SOCKET_H
#define BITBUX_NET_SOCKET_H

#include <string>

#include "core_types.h"
#include "net_address.h"

static const int SOCKET_INVALID = -1;
static const int SOCKET_LISTEN_BACKLOG = 32;

// Thin wrapper over a BSD stream socket descriptor. Copies share the
// descriptor; Close is called explicitly by the owner.
class CSocket {
public:
    CSocket();
    explicit CSocket(int fd);

    bool IsValid() const;
    int Fd() const;

    // Connects with a timeout. The socket is left in blocking mode.
    bool Connect(const CService& peer, int timeoutMs);

    // Binds to the given address (null means any) and listens.
    bool Listen(const CService& local);

    // Accepts one connection; fills peer with the remote endpoint.
    bool Accept(CSocket& out, CService& peer);

    // Waits until the socket is readable or writable. Returns 1 when
    // ready, 0 on timeout and -1 on error.
    int WaitReadable(int timeoutMs);
    int WaitWritable(int timeoutMs);

    // Single send or receive call. Returns the number of bytes moved, 0
    // when the peer closed the connection (Recv only), -1 on error and -2
    // when the call would block or was interrupted.
    int Send(const unsigned char* data, size_t len);
    int Recv(unsigned char* data, size_t len);

    // Sends or receives exactly len bytes or fails, with a timeout for
    // each wait.
    bool SendAll(const unsigned char* data, size_t len, int timeoutMs);
    bool RecvAll(unsigned char* data, size_t len, int timeoutMs);

    bool SetNonBlocking(bool enabled);
    bool SetReuseAddress();
    bool SetNoDelay();

    void Close();

    // Text of the last socket error of the calling thread.
    static std::string LastError();

private:
    int m_fd;
};

// rename orphan block handling during reindex
// inline shutdown sequence on shutdown
// rename descriptor parse
// optimize descriptor parse
// consolidate miner policy check on shutdown
#endif
