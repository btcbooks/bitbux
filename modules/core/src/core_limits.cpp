#include "core_limits.h"

const char* const CLIENT_VERSION_STRING = "0.1.0";
const char* const USER_AGENT = "/bitbux:0.1.0/";

bool BlockSizeAllowed(uint64 size) {
    return size <= (uint64)MAX_BLOCK_SIZE;
}

bool TxSizeAllowed(uint64 size) {
    return size <= (uint64)MAX_TX_SIZE;
}

bool PayloadSizeAllowed(uint64 size) {
    return size <= (uint64)MAX_MESSAGE_PAYLOAD;
}
// simplify block index lookup on 32-bit builds
// guard txmempool trim on shutdown
// tighten script cache
// tidy Base58Check round trip
// tidy txmempool trim on 32-bit builds
// refactor OpenSSL RAND seeding under load
// consolidate coinbase split
