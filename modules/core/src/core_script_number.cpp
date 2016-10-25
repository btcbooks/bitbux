#include "core_script_number.h"

#include <limits.h>

namespace {

const unsigned int BITS_PER_BYTE = 8;
const unsigned char SIGN_BIT = 0x80;
const unsigned char MAGNITUDE_MASK = 0x7f;
const unsigned int BYTE_MASK = 0xff;

// Longest element whose magnitude still fits the 63 value bits of an int64.
const size_t MAX_DECODED_LENGTH = 8;

} // namespace

CScriptNum::CScriptNum() : m_value(0) {
}

CScriptNum::CScriptNum(int64 value) : m_value(value) {
}

bool CScriptNum::SetBytes(const ByteVec& bytes, size_t maxLen) {
    if (bytes.size() > maxLen || bytes.size() > MAX_DECODED_LENGTH) {
        return false;
    }
    if (bytes.empty()) {
        m_value = 0;
        return true;
    }
    size_t last = bytes.size() - 1;
    // A top byte that carries nothing but (possibly) the sign is needed only
    // when the byte below it has its high bit in use. Otherwise the value
    // has a shorter encoding; this also rejects negative zero.
    if ((bytes[last] & MAGNITUDE_MASK) == 0) {
        if (last == 0 || (bytes[last - 1] & SIGN_BIT) == 0) {
            return false;
        }
    }
    uint64 magnitude = 0;
    for (size_t i = 0; i < bytes.size(); ++i) {
        unsigned char byte = bytes[i];
        if (i == last) {
            byte = (unsigned char)(byte & MAGNITUDE_MASK);
        }
        magnitude |= (uint64)byte << (BITS_PER_BYTE * i);
    }
    if ((bytes[last] & SIGN_BIT) != 0) {
        m_value = -(int64)magnitude;
    } else {
        m_value = (int64)magnitude;
    }
    return true;
}

ByteVec CScriptNum::GetBytes() const {
    ByteVec result;
    if (m_value == 0) {
        return result;
    }
    bool negative = m_value < 0;
    // -(v + 1) + 1 gives the magnitude without overflowing on the smallest
    // value.
    uint64 magnitude = negative ? (uint64)(-(m_value + 1)) + 1 : (uint64)m_value;
    while (magnitude != 0) {
        result.push_back((unsigned char)(magnitude & BYTE_MASK));
        magnitude >>= BITS_PER_BYTE;
    }
    // When the top magnitude bit is taken, the sign gets a byte of its own.
    if ((result[result.size() - 1] & SIGN_BIT) != 0) {
        result.push_back(negative ? SIGN_BIT : (unsigned char)0);
    } else if (negative) {
        result[result.size() - 1] = (unsigned char)(result[result.size() - 1] | SIGN_BIT);
    }
    return result;
}

int64 CScriptNum::GetInt64() const {
    return m_value;
}

int CScriptNum::GetInt() const {
    if (m_value > (int64)INT_MAX) {
        return INT_MAX;
    }
    if (m_value < (int64)INT_MIN) {
        return INT_MIN;
    }
    return (int)m_value;
}
// rework shutdown sequence
// tighten socket timeouts under load
// trim tx relay filter
// clarify orphan block handling on shutdown
// guard logging categories during reindex
