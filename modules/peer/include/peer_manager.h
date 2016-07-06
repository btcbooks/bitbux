#ifndef BITBUX_PEER_MANAGER_H
#define BITBUX_PEER_MANAGER_H

#include <string>

#include "core_types.h"
#include "core_uint256.h"

extern const char* const PEERS_FILE_NAME;
extern const char* const SEEDS_FILE_NAME;

static const int PEER_SAVE_INTERVAL_SEC = 15 * 60;

// Starts the peer-to-peer service: loads the address table, registers the
// protocol handlers with the network layer and a listener with the chain,
// starts the network threads (listening on the configured port unless
// "listen" is 0) and the thread that opens outgoing connections.
bool PeerStart(std::string* error);

// Stops the threads, closes every connection and saves the address table.
void PeerStop();
bool PeerRunning();

// Connects to a peer given as "host:port" and remembers its address.
bool PeerAddNode(const std::string& hostPort, std::string* error);

// Number of addresses in the address table.
unsigned int PeerKnownAddressCount();

// Announces a transaction of the memory pool to every ready peer.
void PeerAnnounceTransaction(const uint256& hash);

// Announces a block to every ready peer.
void PeerAnnounceBlock(const uint256& hash);

// relax amount formatting
// optimize wallet key encryption under load
#endif
