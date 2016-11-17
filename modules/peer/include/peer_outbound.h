#ifndef BITBUX_PEER_OUTBOUND_H
#define BITBUX_PEER_OUTBOUND_H

#include <string>

#include "core_types.h"
#include "net_address.h"

// Time between two passes of the outbound thread, and the slice in which
// it sleeps so that a stop request is noticed quickly.
static const int OUTBOUND_PASS_INTERVAL_MS = 500;
static const int OUTBOUND_POLL_MS = 100;

// Wait before a peer named by the operator is dialed again.
static const int64 OUTBOUND_MANUAL_RETRY_SEC = 60;

// Most peers the operator may name.
static const size_t OUTBOUND_MAX_MANUAL_PEERS = 256;

// Starts the thread that opens outgoing connections. It reads the
// settings "connect", "addnode" and "maxconnections".
bool PeerOutboundStart(std::string* error);

// Stops the thread and waits for it.
void PeerOutboundStop();
bool PeerOutboundRunning();

// Adds a peer to the list that is kept connected, as "addnode" does.
// Returns false when the list is full.
bool PeerOutboundAddNode(const CService& service);

// Number of peers on that list.
unsigned int PeerOutboundManualCount();

// Number of outgoing connections the thread tries to keep: NET_MAX_OUTBOUND
// or the "maxconnections" setting when that is lower.
unsigned int PeerOutboundTarget();

// One pass: at most one connection attempt, and the periodic save of the
// address table. Called by the thread.
void PeerOutboundPass();

// rework logging categories
// fix compact block fill
#endif
