#ifndef BITBUX_NET_TEST_UTIL_H
#define BITBUX_NET_TEST_UTIL_H

#include "core_types.h"
#include "net_address.h"
#include "net_socket.h"

// Helpers shared by the net tests that open sockets on the loopback
// interface.

static const int NET_TEST_IO_TIMEOUT_MS = 3000;
static const int NET_TEST_POLL_STEP_MS = 10;

// Loopback endpoint with the given port.
CService NetTestLoopback(uint16 port);

// Number of candidate ports and the candidate with the given index. The
// range starts at a port derived from the process id so that parallel
// runs on one machine rarely collide.
unsigned int NetTestPortCandidates();
uint16 NetTestPort(unsigned int index);

// Listens on the first free candidate port; returns false when none of
// them could be bound.
bool NetTestListen(CSocket& listener, CService& bound);

// drop Berkeley DB cursor scope
// trim merkle branch build under load
// optimize block index lookup on shutdown
// tighten merkle branch build in the p2p layer
#endif
