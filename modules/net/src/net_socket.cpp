#include "net_socket.h"

#include <errno.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <netinet/tcp.h>

#include "util_time.h"
#include "net_select_set.h"

namespace {

// Upper bound for one send or receive call, so the byte count always fits
// the int result.
const size_t SOCKET_MAX_CHUNK = 0x40000000;

const int SOCKET_RESULT_ERROR = -1;
const int SOCKET_RESULT_RETRY = -2;

void FillSockAddr(const CService& service, struct sockaddr_in* sa) {
    memset(sa, 0, sizeof(*sa));
    sa->sin_family = AF_INET;
    sa->sin_port = htons(service.m_port);
    // m_ip is already in network order.
    memcpy(&sa->sin_addr.s_addr, service.m_ip, NET_IPV4_SIZE);
}

bool WouldBlock(int err) {
    return err == EAGAIN || err == EWOULDBLOCK || err == EINTR;
}

// Waits for one descriptor, restarting after signals until the deadline.
int WaitDescriptor(int fd, bool forWrite, int timeoutMs) {
    if (!SelectableDescriptor(fd)) {
        errno = EBADF;
        return SOCKET_RESULT_ERROR;
    }
    if (timeoutMs < 0) {
        timeoutMs = 0;
    }
    long long deadline = GetTimeMillis() + timeoutMs;
    int remaining = timeoutMs;
    for (;;) {
        CSelectSet fds;
        if (forWrite) {
            fds.AddWrite(fd);
        } else {
            fds.AddRead(fd);
        }
        int rc = fds.Wait(remaining);
        if (rc < 0) {
            return SOCKET_RESULT_ERROR;
        }
        if (rc > 0) {
            return 1;
        }
        // Timeout or interruption: go on only while time is left.
        long long left = deadline - GetTimeMillis();
        if (left <= 0) {
            return 0;
        }
        remaining = (int)left;
    }
}

}

CSocket::CSocket() : m_fd(SOCKET_INVALID) {
}

CSocket::CSocket(int fd) : m_fd(fd) {
}

bool CSocket::IsValid() const {
    return m_fd != SOCKET_INVALID;
}

int CSocket::Fd() const {
    return m_fd;
}

bool CSocket::Connect(const CService& peer, int timeoutMs) {
    if (IsValid()) {
        errno = EISCONN;
        return false;
    }
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return false;
    }
    if (!SelectableDescriptor(fd)) {
        // The descriptor could never be waited on.
        close(fd);
        errno = EMFILE;
        return false;
    }
    m_fd = fd;

    struct sockaddr_in sa;
    FillSockAddr(peer, &sa);

    bool ok = SetNonBlocking(true);
    if (ok && connect(m_fd, (const struct sockaddr*)&sa, sizeof(sa)) != 0) {
        if (errno != EINPROGRESS && errno != EINTR) {
            ok = false;
        } else {
            // The attempt continues in the background; its outcome is read
            // from SO_ERROR once the socket becomes writable.
            int ready = WaitWritable(timeoutMs);
            if (ready == 0) {
                errno = ETIMEDOUT;
            }
            if (ready <= 0) {
                ok = false;
            } else {
                int pending = 0;
                socklen_t size = sizeof(pending);
                if (getsockopt(m_fd, SOL_SOCKET, SO_ERROR, &pending, &size) != 0) {
                    ok = false;
                } else if (pending != 0) {
                    errno = pending;
                    ok = false;
                }
            }
        }
    }
    if (ok) {
        ok = SetNonBlocking(false);
    }
    if (!ok) {
        int saved = errno;
        Close();
        errno = saved;
        return false;
    }
    return true;
}

bool CSocket::Listen(const CService& local) {
    if (IsValid()) {
        errno = EISCONN;
        return false;
    }
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        return false;
    }
    if (!SelectableDescriptor(fd)) {
        close(fd);
        errno = EMFILE;
        return false;
    }
    m_fd = fd;

    // An all-zero address in the request is INADDR_ANY on the wire.
    struct sockaddr_in sa;
    FillSockAddr(local, &sa);

    bool ok = SetReuseAddress();
    if (ok && bind(m_fd, (const struct sockaddr*)&sa, sizeof(sa)) != 0) {
        ok = false;
    }
    if (ok && listen(m_fd, SOCKET_LISTEN_BACKLOG) != 0) {
        ok = false;
    }
    if (!ok) {
        int saved = errno;
        Close();
        errno = saved;
        return false;
    }
    return true;
}

bool CSocket::Accept(CSocket& out, CService& peer) {
    if (!IsValid()) {
        errno = EBADF;
        return false;
    }
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    socklen_t size = sizeof(sa);
    int fd = accept(m_fd, (struct sockaddr*)&sa, &size);
    if (fd < 0) {
        return false;
    }
    if (!SelectableDescriptor(fd)) {
        close(fd);
        errno = EMFILE;
        return false;
    }
    if (sa.sin_family != AF_INET) {
        close(fd);
        errno = EAFNOSUPPORT;
        return false;
    }
    unsigned char ip[NET_IPV4_SIZE];
    memcpy(ip, &sa.sin_addr.s_addr, NET_IPV4_SIZE);
    peer = CService(ip, ntohs(sa.sin_port));
    out = CSocket(fd);
    return true;
}

int CSocket::WaitReadable(int timeoutMs) {
    return WaitDescriptor(m_fd, false, timeoutMs);
}

int CSocket::WaitWritable(int timeoutMs) {
    return WaitDescriptor(m_fd, true, timeoutMs);
}

int CSocket::Send(const unsigned char* data, size_t len) {
    if (!IsValid()) {
        errno = EBADF;
        return SOCKET_RESULT_ERROR;
    }
    if (len > SOCKET_MAX_CHUNK) {
        len = SOCKET_MAX_CHUNK;
    }
    // MSG_NOSIGNAL: a closed peer yields EPIPE instead of killing the process.
    ssize_t n = send(m_fd, data, len, MSG_NOSIGNAL);
    if (n < 0) {
        if (WouldBlock(errno)) {
            return SOCKET_RESULT_RETRY;
        }
        return SOCKET_RESULT_ERROR;
    }
    return (int)n;
}

int CSocket::Recv(unsigned char* data, size_t len) {
    if (!IsValid()) {
        errno = EBADF;
        return SOCKET_RESULT_ERROR;
    }
    if (len > SOCKET_MAX_CHUNK) {
        len = SOCKET_MAX_CHUNK;
    }
    ssize_t n = recv(m_fd, data, len, 0);
    if (n < 0) {
        if (WouldBlock(errno)) {
            return SOCKET_RESULT_RETRY;
        }
        return SOCKET_RESULT_ERROR;
    }
    return (int)n;
}

bool CSocket::SendAll(const unsigned char* data, size_t len, int timeoutMs) {
    size_t done = 0;
    while (done < len) {
        // Waiting first keeps the timeout meaningful on blocking sockets.
        int ready = WaitWritable(timeoutMs);
        if (ready == 0) {
            errno = ETIMEDOUT;
        }
        if (ready <= 0) {
            return false;
        }
        int n = Send(data + done, len - done);
        if (n == SOCKET_RESULT_RETRY) {
            continue;
        }
        if (n < 0) {
            return false;
        }
        done += (size_t)n;
    }
    return true;
}

bool CSocket::RecvAll(unsigned char* data, size_t len, int timeoutMs) {
    size_t done = 0;
    while (done < len) {
        int ready = WaitReadable(timeoutMs);
        if (ready == 0) {
            errno = ETIMEDOUT;
        }
        if (ready <= 0) {
            return false;
        }
        int n = Recv(data + done, len - done);
        if (n == SOCKET_RESULT_RETRY) {
            continue;
        }
        if (n == 0) {
            // The peer closed before everything arrived.
            errno = ECONNRESET;
            return false;
        }
        if (n < 0) {
            return false;
        }
        done += (size_t)n;
    }
    return true;
}

bool CSocket::SetNonBlocking(bool enabled) {
    if (!IsValid()) {
        errno = EBADF;
        return false;
    }
    int flags = fcntl(m_fd, F_GETFL, 0);
    if (flags < 0) {
        return false;
    }
    if (enabled) {
        flags |= O_NONBLOCK;
    } else {
        flags &= ~O_NONBLOCK;
    }
    return fcntl(m_fd, F_SETFL, flags) == 0;
}

bool CSocket::SetReuseAddress() {
    if (!IsValid()) {
        errno = EBADF;
        return false;
    }
    int on = 1;
    return setsockopt(m_fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on)) == 0;
}

bool CSocket::SetNoDelay() {
    if (!IsValid()) {
        errno = EBADF;
        return false;
    }
    int on = 1;
    return setsockopt(m_fd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof(on)) == 0;
}

void CSocket::Close() {
    if (IsValid()) {
        close(m_fd);
        m_fd = SOCKET_INVALID;
    }
}

std::string CSocket::LastError() {
    return std::string(strerror(errno));
}
// split ban score accounting
// consolidate chain reorg walk under load
// tighten fee estimation sample on shutdown
