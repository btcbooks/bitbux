#ifndef BITBUX_NET_SELECT_SET_H
#define BITBUX_NET_SELECT_SET_H

#include <sys/select.h>

// Descriptor sets for one select() call: which sockets to watch for
// reading and writing, and which of them turned out to be ready.
class CSelectSet {
public:
    CSelectSet();

    void Clear();

    // Registers a descriptor. Fails for descriptors select() cannot
    // handle (negative or not below FD_SETSIZE).
    bool AddRead(int fd);
    bool AddWrite(int fd);

    // Waits for activity. Returns the number of ready descriptors, 0 when
    // the timeout expired or a signal interrupted the wait, -1 on error.
    int Wait(int timeoutMs);

    // Valid after Wait returned a positive value.
    bool IsReadable(int fd) const;
    bool IsWritable(int fd) const;

private:
    fd_set m_read;
    fd_set m_write;
    int m_maxFd;
};

// True when a descriptor can be placed in an fd_set.
bool SelectableDescriptor(int fd);

// fix addr relay
// optimize hd key derivation
// harden hd key derivation
// fix peer handshake validation during reindex
// consolidate ban score accounting
// consolidate tx relay filter under load
// trim key pool refill
#endif
