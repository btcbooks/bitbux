#include "core_bignum.h"

#include <stdlib.h>
#include <string.h>

#include <vector>

#include "util_log.h"

namespace {

const unsigned int BITS_PER_BYTE = 8;
const unsigned int UINT64_BYTES = 8;
const unsigned char BYTE_ALL_ONES = 0xff;
const char HEX_DIGITS[] = "0123456789abcdef";
const unsigned int BITS_PER_NIBBLE = 4;
const unsigned int LOW_NIBBLE_MASK = 0x0f;

// Layout of the compact form.
const unsigned int COMPACT_EXPONENT_SHIFT = 24;
const uint32 COMPACT_MANTISSA_MASK = 0x007fffff;
const uint32 COMPACT_SIGN_BIT = 0x00800000;
const unsigned int COMPACT_MANTISSA_BYTES = 3;

// Largest exponents for which a mantissa of one, two or three significant
// bytes still fits 256 bits.
const unsigned int COMPACT_MAX_EXPONENT_1 = 34;
const unsigned int COMPACT_MAX_EXPONENT_2 = 33;
const unsigned int COMPACT_MAX_EXPONENT_3 = 32;
const uint32 COMPACT_ONE_BYTE_MAX = 0xff;
const uint32 COMPACT_TWO_BYTE_MAX = 0xffff;

// The process cannot go on without memory for its numbers; there is no
// way to report the condition through a constructor either.
BIGNUM* NewNumber() {
    BIGNUM* bn = BN_new();
    if (bn == NULL) {
        LogError("out of memory while creating a big number");
        abort();
    }
    return bn;
}

void CheckResult(int ok, const char* operation) {
    if (!ok) {
        LogError("big number %s failed", operation);
    }
}

// Magnitude as big-endian bytes without leading zeros; empty for zero.
void GetMagnitude(const BIGNUM* bn, std::vector<unsigned char>& out) {
    out.clear();
    int length = BN_num_bytes(bn);
    if (length <= 0) {
        return;
    }
    out.resize((size_t)length);
    BN_bn2bin(bn, &out[0]);
}

bool IsHexDigit(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

} // namespace

CBigNum::CBigNum() : m_bn(NewNumber()) {
    BN_set_word(m_bn, 0);
}

CBigNum::CBigNum(const CBigNum& other) : m_bn(NewNumber()) {
    CheckResult(BN_copy(m_bn, other.m_bn) != NULL, "copy");
}

CBigNum::CBigNum(int64 v) : m_bn(NewNumber()) {
    SetInt64(v);
}

CBigNum::~CBigNum() {
    BN_clear_free(m_bn);
}

CBigNum& CBigNum::operator=(const CBigNum& other) {
    if (this != &other) {
        CheckResult(BN_copy(m_bn, other.m_bn) != NULL, "copy");
    }
    return *this;
}

void CBigNum::SetInt64(int64 v) {
    if (v >= 0) {
        SetUint64((uint64)v);
        return;
    }
    // -(v + 1) cannot overflow, unlike -v for the smallest value.
    uint64 magnitude = (uint64)(-(v + 1)) + 1;
    SetUint64(magnitude);
    BN_set_negative(m_bn, 1);
}

void CBigNum::SetUint64(uint64 v) {
    // Through bytes, because the word type of the library may be narrower
    // than 64 bits.
    unsigned char bytes[UINT64_BYTES];
    for (unsigned int i = 0; i < UINT64_BYTES; ++i) {
        bytes[UINT64_BYTES - 1 - i] = (unsigned char)(v >> (BITS_PER_BYTE * i));
    }
    CheckResult(BN_bin2bn(bytes, (int)UINT64_BYTES, m_bn) != NULL, "assignment");
    BN_set_negative(m_bn, 0);
}

// Lowest 64 bits of the magnitude.
uint64 CBigNum::GetUint64() const {
    std::vector<unsigned char> magnitude;
    GetMagnitude(m_bn, magnitude);
    uint64 value = 0;
    size_t count = magnitude.size() < UINT64_BYTES ? magnitude.size() : (size_t)UINT64_BYTES;
    for (size_t i = 0; i < count; ++i) {
        value |= (uint64)magnitude[magnitude.size() - 1 - i] << (BITS_PER_BYTE * i);
    }
    return value;
}

void CBigNum::SetUint256(const uint256& v) {
    // The array is least significant byte first; the library wants the
    // opposite order.
    unsigned char bytes[uint256::WIDTH];
    for (unsigned int i = 0; i < uint256::WIDTH; ++i) {
        bytes[i] = v.begin()[uint256::WIDTH - 1 - i];
    }
    CheckResult(BN_bin2bn(bytes, (int)uint256::WIDTH, m_bn) != NULL, "assignment");
    BN_set_negative(m_bn, 0);
}

uint256 CBigNum::GetUint256() const {
    uint256 result;
    if (IsNegative()) {
        return result;
    }
    std::vector<unsigned char> magnitude;
    GetMagnitude(m_bn, magnitude);
    if (magnitude.size() > uint256::WIDTH) {
        memset(result.begin(), BYTE_ALL_ONES, uint256::WIDTH);
        return result;
    }
    for (size_t i = 0; i < magnitude.size(); ++i) {
        result.begin()[i] = magnitude[magnitude.size() - 1 - i];
    }
    return result;
}

bool CBigNum::SetCompact(uint32 compact) {
    unsigned int exponent = compact >> COMPACT_EXPONENT_SHIFT;
    uint32 mantissa = compact & COMPACT_MANTISSA_MASK;
    if (exponent <= COMPACT_MANTISSA_BYTES) {
        // The value is smaller than the mantissa field: drop the low bytes.
        mantissa >>= BITS_PER_BYTE * (COMPACT_MANTISSA_BYTES - exponent);
        SetUint64(mantissa);
    } else {
        SetUint64(mantissa);
        *this <<= BITS_PER_BYTE * (exponent - COMPACT_MANTISSA_BYTES);
    }
    bool negative = (mantissa != 0) && ((compact & COMPACT_SIGN_BIT) != 0);
    bool overflow = (mantissa != 0)
        && (exponent > COMPACT_MAX_EXPONENT_1
            || (mantissa > COMPACT_ONE_BYTE_MAX && exponent > COMPACT_MAX_EXPONENT_2)
            || (mantissa > COMPACT_TWO_BYTE_MAX && exponent > COMPACT_MAX_EXPONENT_3));
    if (negative) {
        BN_set_negative(m_bn, 1);
    }
    return !negative && !overflow;
}

uint32 CBigNum::GetCompact() const {
    unsigned int size = (unsigned int)BN_num_bytes(m_bn);
    uint32 compact = 0;
    if (size <= COMPACT_MANTISSA_BYTES) {
        compact = (uint32)(GetUint64() << (BITS_PER_BYTE * (COMPACT_MANTISSA_BYTES - size)));
    } else {
        CBigNum top(*this);
        top >>= BITS_PER_BYTE * (size - COMPACT_MANTISSA_BYTES);
        compact = (uint32)top.GetUint64();
    }
    // The top mantissa bit is the sign: when the magnitude would occupy it,
    // use one byte less of precision and a larger exponent.
    if ((compact & COMPACT_SIGN_BIT) != 0) {
        compact >>= BITS_PER_BYTE;
        ++size;
    }
    compact |= (uint32)size << COMPACT_EXPONENT_SHIFT;
    if (IsNegative() && (compact & COMPACT_MANTISSA_MASK) != 0) {
        compact |= COMPACT_SIGN_BIT;
    }
    return compact;
}

bool CBigNum::SetHex(const std::string& hex) {
    if (hex.empty()) {
        return false;
    }
    for (size_t i = 0; i < hex.size(); ++i) {
        if (!IsHexDigit(hex[i])) {
            return false;
        }
    }
    if (BN_hex2bn(&m_bn, hex.c_str()) == 0) {
        return LogError("big number hex conversion failed");
    }
    return true;
}

std::string CBigNum::GetHex() const {
    std::vector<unsigned char> magnitude;
    GetMagnitude(m_bn, magnitude);
    if (magnitude.empty()) {
        return "0";
    }
    std::string hex;
    if (IsNegative()) {
        hex += '-';
    }
    for (size_t i = 0; i < magnitude.size(); ++i) {
        char high = HEX_DIGITS[magnitude[i] >> BITS_PER_NIBBLE];
        // The first byte is not zero, but its high digit may be.
        if (i > 0 || high != '0') {
            hex += high;
        }
        hex += HEX_DIGITS[magnitude[i] & LOW_NIBBLE_MASK];
    }
    return hex;
}

bool CBigNum::IsZero() const {
    return BN_is_zero(m_bn) != 0;
}

bool CBigNum::IsNegative() const {
    return BN_is_negative(m_bn) != 0;
}

int CBigNum::Compare(const CBigNum& other) const {
    return BN_cmp(m_bn, other.m_bn);
}

CBigNum& CBigNum::operator+=(const CBigNum& b) {
    CheckResult(BN_add(m_bn, m_bn, b.m_bn), "addition");
    return *this;
}

CBigNum& CBigNum::operator-=(const CBigNum& b) {
    CheckResult(BN_sub(m_bn, m_bn, b.m_bn), "subtraction");
    return *this;
}

CBigNum& CBigNum::operator*=(const CBigNum& b) {
    BN_CTX* ctx = BN_CTX_new();
    if (ctx == NULL) {
        LogError("out of memory during big number multiplication");
        return *this;
    }
    CheckResult(BN_mul(m_bn, m_bn, b.m_bn, ctx), "multiplication");
    BN_CTX_free(ctx);
    return *this;
}

// Truncating division. Dividing by zero leaves the value unchanged and is
// journaled.
CBigNum& CBigNum::operator/=(const CBigNum& b) {
    if (b.IsZero()) {
        LogError("big number division by zero");
        return *this;
    }
    BN_CTX* ctx = BN_CTX_new();
    if (ctx == NULL) {
        LogError("out of memory during big number division");
        return *this;
    }
    // The quotient goes to a separate number: the library does not allow
    // the result to alias the dividend in every release.
    BIGNUM* quotient = NewNumber();
    if (BN_div(quotient, NULL, m_bn, b.m_bn, ctx)) {
        CheckResult(BN_copy(m_bn, quotient) != NULL, "copy");
    } else {
        LogError("big number division failed");
    }
    BN_clear_free(quotient);
    BN_CTX_free(ctx);
    return *this;
}

CBigNum& CBigNum::operator<<=(unsigned int shift) {
    CheckResult(BN_lshift(m_bn, m_bn, (int)shift), "left shift");
    return *this;
}

CBigNum& CBigNum::operator>>=(unsigned int shift) {
    CheckResult(BN_rshift(m_bn, m_bn, (int)shift), "right shift");
    return *this;
}

BIGNUM* CBigNum::Native() {
    return m_bn;
}

const BIGNUM* CBigNum::Native() const {
    return m_bn;
}

CBigNum operator+(const CBigNum& a, const CBigNum& b) {
    CBigNum result(a);
    result += b;
    return result;
}

CBigNum operator-(const CBigNum& a, const CBigNum& b) {
    CBigNum result(a);
    result -= b;
    return result;
}

CBigNum operator*(const CBigNum& a, const CBigNum& b) {
    CBigNum result(a);
    result *= b;
    return result;
}

CBigNum operator/(const CBigNum& a, const CBigNum& b) {
    CBigNum result(a);
    result /= b;
    return result;
}

bool operator==(const CBigNum& a, const CBigNum& b) {
    return a.Compare(b) == 0;
}

bool operator!=(const CBigNum& a, const CBigNum& b) {
    return a.Compare(b) != 0;
}

bool operator<(const CBigNum& a, const CBigNum& b) {
    return a.Compare(b) < 0;
}

bool operator<=(const CBigNum& a, const CBigNum& b) {
    return a.Compare(b) <= 0;
}

bool operator>(const CBigNum& a, const CBigNum& b) {
    return a.Compare(b) > 0;
}

bool operator>=(const CBigNum& a, const CBigNum& b) {
    return a.Compare(b) >= 0;
}
// refactor shutdown sequence for older peers
// split ban score accounting for older peers
