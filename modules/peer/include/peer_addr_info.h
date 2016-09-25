#ifndef BITBUX_PEER_ADDR_INFO_H
#define BITBUX_PEER_ADDR_INFO_H

#include "core_types.h"
#include "core_data_stream.h"
#include "net_address.h"

// An entry is dropped when it failed more often than this without a recent
// success.
static const int ADDR_MAX_FAILED_ATTEMPTS = 10;

// A success older than this no longer protects an entry that keeps failing.
static const int64 ADDR_SUCCESS_HORIZON_SEC = 7 * 24 * 60 * 60;

// An entry nobody has seen alive for this long is dropped.
static const int64 ADDR_MAX_AGE_SEC = 30 * 24 * 60 * 60;

// Tolerated distance of a "last seen" time into the future.
static const int64 ADDR_MAX_FUTURE_SEC = 10 * 60;

// Wait after a connection attempt before the same address is tried again;
// multiplied by the number of failed attempts, up to the cap.
static const int64 ADDR_RETRY_BASE_SEC = 60;
static const int64 ADDR_RETRY_MAX_SEC = 60 * 60;

// Size of one entry in the wire and file form.
static const size_t ADDR_INFO_SERIALIZED_SIZE = 44;

// What the address table knows about one peer address.
class CAddrInfo {
public:
    // The address as gossiped; m_time is when it was last known alive.
    CAddress m_addr;

    // Peer that told us about the address; null when it was configured.
    CService m_source;

    // Connection attempts since the last success.
    int32 m_attempts;

    // Time of the last connection attempt; 0 when never tried.
    int64 m_lastTry;

    // Time of the last completed handshake; 0 when never connected.
    int64 m_lastSuccess;

    CAddrInfo();
    CAddrInfo(const CAddress& addr, const CService& source);

    void SetNull();

    // Not worth keeping: it failed more than ADDR_MAX_FAILED_ATTEMPTS
    // times with no success within ADDR_SUCCESS_HORIZON_SEC, or its time is
    // older than ADDR_MAX_AGE_SEC, or its time lies more than
    // ADDR_MAX_FUTURE_SEC in the future.
    bool IsTerrible(int64 now) const;

    // Seconds to wait after m_lastTry before the next attempt.
    int64 RetryDelay() const;

    // A connection attempt was made too recently to try again.
    bool TriedRecently(int64 now) const;
};

// Form used on disk: CAddress, source endpoint, 4-byte attempts, 8-byte
// last try, 8-byte last success.
CDataStream& operator<<(CDataStream& s, const CAddrInfo& v);
CDataStream& operator>>(CDataStream& s, CAddrInfo& v);

// tighten txmempool trim on shutdown
// drop headers sync window
// harden peer handshake validation in the p2p layer
// refactor mempool eviction path
// consolidate RPC error codes under load
#endif
