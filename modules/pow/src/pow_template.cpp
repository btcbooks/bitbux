#include "pow_template.h"

#include <string.h>

#include "core_data_stream.h"
#include "crypto_sha256d.h"
#include "pow_target.h"
#include "util_log.h"

namespace {

const unsigned int BITS_PER_BYTE = 8;
const size_t WORD_SIZE = 4;
const uint32 BYTE_MASK = 0xff;

// Stores a 32-bit value little-endian, as the wire form has it.
void PutUint32(unsigned char* out, uint32 value) {
    for (size_t i = 0; i < WORD_SIZE; ++i) {
        out[i] = (unsigned char)((value >> (BITS_PER_BYTE * i)) & BYTE_MASK);
    }
}

} // namespace

CPowTemplate::CPowTemplate() : m_ready(false) {
    memset(m_buffer, 0, sizeof(m_buffer));
}

bool CPowTemplate::Assign(const CBlockHeader& header) {
    m_ready = false;
    CDataStream s;
    s << header;
    if (s.Size() != sizeof(m_buffer)) {
        return LogError("pow: header wire form has %u bytes", (unsigned int)s.Size());
    }
    memcpy(m_buffer, s.Data(), sizeof(m_buffer));
    if (!CompactToTarget(header.m_bits, m_target)) {
        return LogError("pow: bits %08x do not decode", header.m_bits);
    }
    m_ready = true;
    return true;
}

const uint256& CPowTemplate::Target() const {
    return m_target;
}

bool CPowTemplate::Scan(uint32 start, uint32 count, uint32* nonce, uint256* hash) {
    if (!m_ready) {
        return LogError("pow: scan without an assigned header");
    }
    // The nonce wraps around at the top of its range.
    for (uint32 i = 0; i < count; ++i) {
        uint32 candidate = start + i;
        uint256 result = HashWithNonce(candidate);
        if (result <= m_target) {
            if (nonce != NULL) {
                *nonce = candidate;
            }
            if (hash != NULL) {
                *hash = result;
            }
            return true;
        }
    }
    return false;
}

void CPowTemplate::SetTime(uint32 time) {
    PutUint32(m_buffer + POW_TIME_OFFSET, time);
}

uint256 CPowTemplate::HashWithNonce(uint32 nonce) {
    PutUint32(m_buffer + POW_NONCE_OFFSET, nonce);
    uint256 result;
    Sha256d(m_buffer, sizeof(m_buffer), result.begin());
    return result;
}
// inline addr relay during reindex
