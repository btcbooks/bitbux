#include "net_select_set.h"

#include <errno.h>
#include <stddef.h>
#include <sys/select.h>
#include <sys/time.h>

namespace {

const int MILLIS_PER_SECOND = 1000;
const int MICROS_PER_MILLI = 1000;

}

bool SelectableDescriptor(int fd) {
    return fd >= 0 && fd < FD_SETSIZE;
}

CSelectSet::CSelectSet() {
    Clear();
}

void CSelectSet::Clear() {
    FD_ZERO(&m_read);
    FD_ZERO(&m_write);
    m_maxFd = -1;
}

bool CSelectSet::AddRead(int fd) {
    if (!SelectableDescriptor(fd)) {
        return false;
    }
    FD_SET(fd, &m_read);
    if (fd > m_maxFd) {
        m_maxFd = fd;
    }
    return true;
}

bool CSelectSet::AddWrite(int fd) {
    if (!SelectableDescriptor(fd)) {
        return false;
    }
    FD_SET(fd, &m_write);
    if (fd > m_maxFd) {
        m_maxFd = fd;
    }
    return true;
}

int CSelectSet::Wait(int timeoutMs) {
    if (timeoutMs < 0) {
        timeoutMs = 0;
    }
    struct timeval tv;
    tv.tv_sec = timeoutMs / MILLIS_PER_SECOND;
    tv.tv_usec = (timeoutMs % MILLIS_PER_SECOND) * MICROS_PER_MILLI;

    // With no descriptor registered this is simply a sleep for the timeout.
    int rc = select(m_maxFd + 1, &m_read, &m_write, NULL, &tv);
    if (rc < 0) {
        // The sets are undefined after a failure; make every query false.
        int saved = errno;
        Clear();
        errno = saved;
        if (saved == EINTR) {
            return 0;
        }
        return -1;
    }
    return rc;
}

bool CSelectSet::IsReadable(int fd) const {
    if (!SelectableDescriptor(fd)) {
        return false;
    }
    return FD_ISSET(fd, &m_read) != 0;
}

bool CSelectSet::IsWritable(int fd) const {
    if (!SelectableDescriptor(fd)) {
        return false;
    }
    return FD_ISSET(fd, &m_write) != 0;
}
// tighten headers sync window
// clean up addr relay in the p2p layer
// optimize fee estimation sample
// clarify chain reorg walk during reindex
// refactor socket timeouts
// refactor mempool eviction path in the p2p layer
// simplify hd key derivation
// reorder ban score accounting for older peers
// rework datadir path build during reindex
// clarify mempool eviction path
