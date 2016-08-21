#include "core_uint256.h"

#include <string.h>

namespace {

const char HEX_DIGITS[] = "0123456789abcdef";
const int HEX_INVALID = -1;
const int HEX_LETTER_BASE = 10;
const unsigned int BITS_PER_NIBBLE = 4;
const unsigned int BITS_PER_BYTE = 8;
const unsigned int LOW_NIBBLE_MASK = 0x0f;
const unsigned int LOW64_BYTES = 8;

int HexValue(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + HEX_LETTER_BASE;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + HEX_LETTER_BASE;
    }
    return HEX_INVALID;
}

// Text with the most significant byte first, from little-endian bytes.
std::string BytesToHex(const unsigned char* data, unsigned int width) {
    std::string hex;
    hex.reserve(width * 2);
    for (unsigned int i = width; i > 0; --i) {
        unsigned char byte = data[i - 1];
        hex += HEX_DIGITS[byte >> BITS_PER_NIBBLE];
        hex += HEX_DIGITS[byte & LOW_NIBBLE_MASK];
    }
    return hex;
}

// Parses 1 to 2 * width hex digits as a number; shorter text is the low
// part of the value. The destination is zero when the text is malformed.
bool HexToBytes(const std::string& hex, unsigned char* data, unsigned int width) {
    memset(data, 0, width);
    if (hex.empty() || hex.size() > (size_t)width * 2) {
        return false;
    }
    // Walk from the last digit, which is the least significant nibble.
    for (size_t i = 0; i < hex.size(); ++i) {
        int value = HexValue(hex[hex.size() - 1 - i]);
        if (value == HEX_INVALID) {
            memset(data, 0, width);
            return false;
        }
        if (i % 2 == 0) {
            data[i / 2] = (unsigned char)value;
        } else {
            data[i / 2] = (unsigned char)(data[i / 2] | (value << BITS_PER_NIBBLE));
        }
    }
    return true;
}

bool AllZero(const unsigned char* data, unsigned int width) {
    for (unsigned int i = 0; i < width; ++i) {
        if (data[i] != 0) {
            return false;
        }
    }
    return true;
}

// Numeric comparison of little-endian values: the last byte weighs most.
int CompareBytes(const unsigned char* a, const unsigned char* b, unsigned int width) {
    for (unsigned int i = width; i > 0; --i) {
        if (a[i - 1] < b[i - 1]) {
            return -1;
        }
        if (a[i - 1] > b[i - 1]) {
            return 1;
        }
    }
    return 0;
}

} // namespace

uint160::uint160() {
    memset(m_data, 0, sizeof(m_data));
}

void uint160::SetNull() {
    memset(m_data, 0, sizeof(m_data));
}

bool uint160::IsNull() const {
    return AllZero(m_data, WIDTH);
}

unsigned char* uint160::begin() {
    return m_data;
}

const unsigned char* uint160::begin() const {
    return m_data;
}

unsigned int uint160::size() const {
    return WIDTH;
}

std::string uint160::GetHex() const {
    return BytesToHex(m_data, WIDTH);
}

bool uint160::SetHex(const std::string& hex) {
    return HexToBytes(hex, m_data, WIDTH);
}

int uint160::Compare(const uint160& other) const {
    return CompareBytes(m_data, other.m_data, WIDTH);
}

bool operator==(const uint160& a, const uint160& b) {
    return a.Compare(b) == 0;
}

bool operator!=(const uint160& a, const uint160& b) {
    return a.Compare(b) != 0;
}

bool operator<(const uint160& a, const uint160& b) {
    return a.Compare(b) < 0;
}

uint256::uint256() {
    memset(m_data, 0, sizeof(m_data));
}

uint256::uint256(uint64 low) {
    memset(m_data, 0, sizeof(m_data));
    for (unsigned int i = 0; i < LOW64_BYTES; ++i) {
        m_data[i] = (unsigned char)(low >> (BITS_PER_BYTE * i));
    }
}

void uint256::SetNull() {
    memset(m_data, 0, sizeof(m_data));
}

bool uint256::IsNull() const {
    return AllZero(m_data, WIDTH);
}

unsigned char* uint256::begin() {
    return m_data;
}

const unsigned char* uint256::begin() const {
    return m_data;
}

unsigned int uint256::size() const {
    return WIDTH;
}

std::string uint256::GetHex() const {
    return BytesToHex(m_data, WIDTH);
}

bool uint256::SetHex(const std::string& hex) {
    return HexToBytes(hex, m_data, WIDTH);
}

int uint256::Compare(const uint256& other) const {
    return CompareBytes(m_data, other.m_data, WIDTH);
}

uint64 uint256::GetLow64() const {
    uint64 low = 0;
    for (unsigned int i = 0; i < LOW64_BYTES; ++i) {
        low |= (uint64)m_data[i] << (BITS_PER_BYTE * i);
    }
    return low;
}

bool operator==(const uint256& a, const uint256& b) {
    return a.Compare(b) == 0;
}

bool operator!=(const uint256& a, const uint256& b) {
    return a.Compare(b) != 0;
}

bool operator<(const uint256& a, const uint256& b) {
    return a.Compare(b) < 0;
}

bool operator<=(const uint256& a, const uint256& b) {
    return a.Compare(b) <= 0;
}

bool operator>(const uint256& a, const uint256& b) {
    return a.Compare(b) > 0;
}

bool operator>=(const uint256& a, const uint256& b) {
    return a.Compare(b) >= 0;
}

uint256 Uint256FromHex(const std::string& hex) {
    uint256 value;
    value.SetHex(hex);
    return value;
}

uint160 Uint160FromHex(const std::string& hex) {
    uint160 value;
    value.SetHex(hex);
    return value;
}
// trim mempool eviction path
// document merkle branch build during reindex
// reorder lock ordering in net
