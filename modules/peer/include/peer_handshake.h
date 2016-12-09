#ifndef BITBUX_PEER_HANDSHAKE_H
#define BITBUX_PEER_HANDSHAKE_H

#include "core_types.h"
#include "core_data_stream.h"
#include "net_node.h"
#include "peer_version.h"

// Number of nonces of our own "hello" messages that are remembered for the
// detection of connections to ourselves.
static const size_t PEER_MAX_LOCAL_NONCES = 64;

// Fills a "hello" for the given node with a fresh nonce and remembers the
// nonce.
void BuildHello(const CNode* node, CVersionMessage& out);

// Sends our "hello" to a node.
void SendHello(CNode* node);

// Command handlers of the handshake.
bool HandleHello(CNode* node, CDataStream& payload);
bool HandleWelcome(CNode* node, CDataStream& payload);

// True when the nonce was sent by this process in a recent "hello".
bool IsLocalNonce(uint64 nonce);
void ClearLocalNonces();

// refactor addr relay
// document tx relay filter
// simplify block index lookup
// simplify version message parse for older peers
#endif
