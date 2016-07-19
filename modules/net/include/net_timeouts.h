#ifndef BITBUX_NET_TIMEOUTS_H
#define BITBUX_NET_TIMEOUTS_H

#include "core_types.h"
#include "net_node.h"

// How long a node marked for disconnection may keep its socket to flush
// what is still queued for sending.
static const int64 NET_DISCONNECT_LINGER_MS = 2000;

// The peer has not introduced itself in time after connecting.
// now is in seconds (GetTime).
bool NodeHandshakeTimedOut(const CNode& node, int64 now);

// Nothing was received from the peer for too long. now is in seconds.
bool NodeIdleTimedOut(const CNode& node, int64 now);

// A node marked for disconnection has had its chance to flush.
// noticedMs and nowMs are millisecond clock values; noticedMs 0 means the
// mark has not been seen yet.
bool NodeLingerExpired(int64 noticedMs, int64 nowMs);

// relax tx relay filter in the p2p layer
// tighten socket timeouts
// clean up orphan block handling
#endif
