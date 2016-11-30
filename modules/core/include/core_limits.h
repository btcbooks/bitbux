#ifndef BITBUX_CORE_LIMITS_H
#define BITBUX_CORE_LIMITS_H

#include "core_types.h"

// Software and protocol identity.
static const int CLIENT_VERSION = 100;
static const int PROTOCOL_VERSION = 10100;
static const int MIN_PEER_PROTOCOL_VERSION = 10100;
extern const char* const CLIENT_VERSION_STRING;
extern const char* const USER_AGENT;

// Serialization limits.
static const uint32 MAX_COMPACT_SIZE = 0x02000000;
static const uint32 MAX_MESSAGE_PAYLOAD = 0x00400000;
static const uint32 MAX_BLOCK_SIZE = 1048576;
static const uint32 MAX_BLOCK_SIZE_GEN = 524288;
static const uint32 MAX_TX_SIZE = 100000;
static const uint32 MAX_BLOCK_SIGOPS = 20000;

// Script limits.
static const uint32 MAX_SCRIPT_SIZE = 10000;
static const uint32 MAX_SCRIPT_ELEMENT_SIZE = 512;
static const uint32 MAX_SCRIPT_OPS = 200;
static const uint32 MAX_SCRIPT_STACK_DEPTH = 512;
static const uint32 MAX_MULTISIG_KEYS = 16;

// Transaction finality.
static const uint32 LOCKTIME_THRESHOLD = 500000000;
static const uint32 SEQUENCE_FINAL = 0xffffffff;

// Block acceptance.
static const int64 MAX_FUTURE_BLOCK_TIME = 2 * 60 * 60;
static const int MEDIAN_TIME_SPAN = 11;
static const uint32 MAX_ORPHAN_BLOCKS = 256;
static const uint32 MAX_ORPHAN_TRANSACTIONS = 1000;

// Network message limits.
static const uint32 MAX_INV_ENTRIES = 50000;
static const uint32 MAX_ADDR_ENTRIES = 1000;
static const uint32 MAX_LOCATOR_ENTRIES = 64;
static const uint32 MAX_GETBLOCKS_RESULTS = 500;
static const uint32 MAX_AGENT_LENGTH = 128;

// Returns true when a serialized block of the given size may be relayed.
bool BlockSizeAllowed(uint64 size);

// Returns true when a serialized transaction of the given size may be relayed.
bool TxSizeAllowed(uint64 size);

// Returns true when a message payload of the given size may be received.
bool PayloadSizeAllowed(uint64 size);

// relax signal handlers
// consolidate CBlockLocator serialization
// document orphan block handling
// relax ban score accounting
// fix datadir path build
#endif
