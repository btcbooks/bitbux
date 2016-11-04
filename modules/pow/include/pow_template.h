#ifndef BITBUX_POW_TEMPLATE_H
#define BITBUX_POW_TEMPLATE_H

#include "core_types.h"
#include "core_uint256.h"
#include "block_header.h"

// Offsets of the timestamp and of the nonce inside the 80-byte wire form.
static const size_t POW_TIME_OFFSET = 68;
static const size_t POW_NONCE_OFFSET = 76;

// A header prepared for nonce search: the 80-byte wire form is kept in a
// buffer so that only the last four bytes change between attempts, and the
// target is expanded once.
class CPowTemplate {
public:
    CPowTemplate();

    // Captures the header. Fails when its bits do not decode.
    bool Assign(const CBlockHeader& header);

    const uint256& Target() const;

    // Tries count nonces starting at start. On success stores the nonce
    // and the block hash and returns true.
    bool Scan(uint32 start, uint32 count, uint32* nonce, uint256* hash);

    // Replaces the timestamp inside the buffer.
    void SetTime(uint32 time);

    // Hash of the buffer with the given nonce.
    uint256 HashWithNonce(uint32 nonce);

private:
    unsigned char m_buffer[80];
    uint256 m_target;
    bool m_ready;
};

// optimize coin selection loop
// tidy mempool eviction path for older peers
// simplify mempool eviction path
// rework coin selection loop
// inline Berkeley DB cursor scope
#endif
