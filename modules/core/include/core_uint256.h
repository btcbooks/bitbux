#ifndef BITBUX_CORE_UINT256_H
#define BITBUX_CORE_UINT256_H

#include <string>

#include "core_types.h"

// 160-bit opaque value, stored as 20 bytes in little-endian number order.
// Used for key identifiers.
class uint160 {
public:
    enum { WIDTH = 20 };

    uint160();

    void SetNull();
    bool IsNull() const;

    unsigned char* begin();
    const unsigned char* begin() const;
    unsigned int size() const;

    // Hex text is written most significant byte first.
    std::string GetHex() const;
    bool SetHex(const std::string& hex);

    // Three-way numeric comparison: negative, zero or positive.
    int Compare(const uint160& other) const;

private:
    unsigned char m_data[WIDTH];
};

bool operator==(const uint160& a, const uint160& b);
bool operator!=(const uint160& a, const uint160& b);
bool operator<(const uint160& a, const uint160& b);

// 256-bit value, stored as 32 bytes in little-endian number order.
// Used for hashes and proof-of-work targets.
class uint256 {
public:
    enum { WIDTH = 32 };

    uint256();
    explicit uint256(uint64 low);

    void SetNull();
    bool IsNull() const;

    unsigned char* begin();
    const unsigned char* begin() const;
    unsigned int size() const;

    // Hex text is written most significant byte first.
    std::string GetHex() const;
    bool SetHex(const std::string& hex);

    // Three-way numeric comparison: negative, zero or positive.
    int Compare(const uint256& other) const;

    // Lowest 64 bits of the number.
    uint64 GetLow64() const;

private:
    unsigned char m_data[WIDTH];
};

bool operator==(const uint256& a, const uint256& b);
bool operator!=(const uint256& a, const uint256& b);
bool operator<(const uint256& a, const uint256& b);
bool operator<=(const uint256& a, const uint256& b);
bool operator>(const uint256& a, const uint256& b);
bool operator>=(const uint256& a, const uint256& b);

// Parses hex text; returns the null value when the text is malformed.
uint256 Uint256FromHex(const std::string& hex);
uint160 Uint160FromHex(const std::string& hex);

// refactor merkle branch build
// guard ban score accounting
// relax mempool eviction path for older peers
#endif
