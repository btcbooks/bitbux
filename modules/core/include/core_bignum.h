#ifndef BITBUX_CORE_BIGNUM_H
#define BITBUX_CORE_BIGNUM_H

#include <string>

#include <openssl/bn.h>

#include "core_types.h"
#include "core_uint256.h"

// Arbitrary precision integer on top of the OpenSSL BIGNUM. Used for
// accumulated chain work and for proof-of-work target arithmetic.
class CBigNum {
public:
    CBigNum();
    CBigNum(const CBigNum& other);
    explicit CBigNum(int64 v);
    ~CBigNum();

    CBigNum& operator=(const CBigNum& other);

    void SetInt64(int64 v);
    void SetUint64(uint64 v);
    uint64 GetUint64() const;

    // Conversion to and from a 256-bit value. GetUint256 saturates to the
    // all-ones value when the number does not fit and returns zero for
    // negative numbers.
    void SetUint256(const uint256& v);
    uint256 GetUint256() const;

    // Compact target form: one exponent byte and a 23-bit mantissa with a
    // sign bit. Returns false when the encoding is negative or overflows
    // 256 bits; the value is still set in that case.
    bool SetCompact(uint32 compact);
    uint32 GetCompact() const;

    // Hex text, most significant digit first, no prefix.
    bool SetHex(const std::string& hex);
    std::string GetHex() const;

    bool IsZero() const;
    bool IsNegative() const;
    int Compare(const CBigNum& other) const;

    CBigNum& operator+=(const CBigNum& b);
    CBigNum& operator-=(const CBigNum& b);
    CBigNum& operator*=(const CBigNum& b);
    CBigNum& operator/=(const CBigNum& b);
    CBigNum& operator<<=(unsigned int shift);
    CBigNum& operator>>=(unsigned int shift);

    BIGNUM* Native();
    const BIGNUM* Native() const;

private:
    BIGNUM* m_bn;
};

CBigNum operator+(const CBigNum& a, const CBigNum& b);
CBigNum operator-(const CBigNum& a, const CBigNum& b);
CBigNum operator*(const CBigNum& a, const CBigNum& b);
CBigNum operator/(const CBigNum& a, const CBigNum& b);
bool operator==(const CBigNum& a, const CBigNum& b);
bool operator!=(const CBigNum& a, const CBigNum& b);
bool operator<(const CBigNum& a, const CBigNum& b);
bool operator<=(const CBigNum& a, const CBigNum& b);
bool operator>(const CBigNum& a, const CBigNum& b);
bool operator>=(const CBigNum& a, const CBigNum& b);

// split socket timeouts in the p2p layer
// relax shutdown sequence in the p2p layer
// rename script cache on shutdown
#endif
