#include "harness.h"

#include <string>

#include "core_bignum.h"
#include "core_uint256.h"

namespace {

const int64 INT64_LOWEST = -9223372036854775807LL - 1;
const int64 INT64_HIGHEST = 9223372036854775807LL;

// Expands a compact value; reports the verdict through *ok.
CBigNum FromCompact(uint32 compact, bool* ok) {
    CBigNum value;
    *ok = value.SetCompact(compact);
    return value;
}

// Compact form of what a compact value expands to.
uint32 Recompact(uint32 compact) {
    CBigNum value;
    value.SetCompact(compact);
    return value.GetCompact();
}

CBigNum FromHex(const std::string& hex) {
    CBigNum value;
    value.SetHex(hex);
    return value;
}

} // namespace

BB_TEST(core_bignum_construct_and_assign) {
    CBigNum zero;
    BB_CHECK(zero.IsZero());
    BB_CHECK(!zero.IsNegative());
    BB_CHECK(zero.GetUint64() == 0);
    BB_CHECK_EQUAL_STR(zero.GetHex(), "0");
    BB_CHECK(zero.Native() != NULL);

    CBigNum five(5);
    BB_CHECK(!five.IsZero());
    BB_CHECK(five.GetUint64() == 5);

    // A copy is independent of its source.
    CBigNum copy(five);
    copy += CBigNum(1);
    BB_CHECK(five.GetUint64() == 5);
    BB_CHECK(copy.GetUint64() == 6);
    CBigNum assigned;
    assigned = copy;
    assigned += CBigNum(1);
    BB_CHECK(copy.GetUint64() == 6);
    BB_CHECK(assigned.GetUint64() == 7);
    CBigNum& self = assigned;
    assigned = self;
    BB_CHECK(assigned.GetUint64() == 7);
}

BB_TEST(core_bignum_64_bit_values) {
    CBigNum value;
    value.SetUint64(0xffffffffffffffffULL);
    BB_CHECK(value.GetUint64() == 0xffffffffffffffffULL);
    BB_CHECK_EQUAL_STR(value.GetHex(), "ffffffffffffffff");
    BB_CHECK(!value.IsNegative());

    // One more no longer fits; the low word wraps to zero.
    value += CBigNum(1);
    BB_CHECK_EQUAL_STR(value.GetHex(), "10000000000000000");
    BB_CHECK(value.GetUint64() == 0);

    value.SetUint64(0x0123456789abcdefULL);
    BB_CHECK(value.GetUint64() == 0x0123456789abcdefULL);
    BB_CHECK_EQUAL_STR(value.GetHex(), "123456789abcdef");

    value.SetInt64(-5);
    BB_CHECK(value.IsNegative());
    BB_CHECK_EQUAL_STR(value.GetHex(), "-5");
    BB_CHECK(value.GetUint64() == 5);
    // Setting an unsigned value clears an earlier sign.
    value.SetUint64(9);
    BB_CHECK(!value.IsNegative());

    // The two extremes of int64 add up to minus one.
    CBigNum lowest(INT64_LOWEST);
    CBigNum highest(INT64_HIGHEST);
    BB_CHECK(lowest.IsNegative());
    BB_CHECK_EQUAL_STR(lowest.GetHex(), "-8000000000000000");
    BB_CHECK_EQUAL_STR(highest.GetHex(), "7fffffffffffffff");
    BB_CHECK(lowest + highest == CBigNum(-1));
    BB_CHECK(CBigNum(0).IsZero());
    BB_CHECK(!CBigNum(0).IsNegative());
}

BB_TEST(core_bignum_arithmetic) {
    CBigNum a = FromHex("123456789abcdef0123456789abcdef0123456789abcdef");
    CBigNum b = FromHex("fedcba9876543210fedcba98");
    BB_CHECK((a + b) - b == a);
    BB_CHECK((a - b) + b == a);
    BB_CHECK((a * b) / b == a);
    BB_CHECK((a * b) / a == b);
    BB_CHECK(a + b == b + a);
    BB_CHECK(a * b == b * a);
    BB_CHECK((a - a).IsZero());
    BB_CHECK(a * CBigNum(0) == CBigNum(0));
    BB_CHECK(a * CBigNum(1) == a);
    BB_CHECK(a / CBigNum(1) == a);

    // Division drops the remainder.
    BB_CHECK(CBigNum(7) / CBigNum(2) == CBigNum(3));
    BB_CHECK(CBigNum(6) / CBigNum(2) == CBigNum(3));
    BB_CHECK(CBigNum(1) / CBigNum(2) == CBigNum(0));
    BB_CHECK(CBigNum(3) - CBigNum(5) == CBigNum(-2));
    BB_CHECK((CBigNum(3) - CBigNum(5)).IsNegative());
    BB_CHECK(CBigNum(-3) * CBigNum(-4) == CBigNum(12));
    BB_CHECK(CBigNum(-3) * CBigNum(4) == CBigNum(-12));

    // Dividing by zero is refused and leaves the dividend as it was.
    CBigNum kept(42);
    kept /= CBigNum(0);
    BB_CHECK(kept == CBigNum(42));

    CBigNum squared(a);
    squared *= squared;
    BB_CHECK(squared / a == a);
}

BB_TEST(core_bignum_shifts) {
    CBigNum one(1);
    CBigNum shifted(one);
    shifted <<= 255;
    BB_CHECK_EQUAL_STR(shifted.GetHex(), "8" + std::string(63, '0'));
    shifted >>= 255;
    BB_CHECK(shifted == one);

    CBigNum value(0xff);
    value <<= 4;
    BB_CHECK(value == CBigNum(0xff0));
    value >>= 8;
    BB_CHECK(value == CBigNum(0xf));
    // Bits shifted out at the bottom are gone.
    value >>= 4;
    BB_CHECK(value.IsZero());
    value <<= 100;
    BB_CHECK(value.IsZero());

    CBigNum same(77);
    same <<= 0;
    BB_CHECK(same == CBigNum(77));
    same >>= 0;
    BB_CHECK(same == CBigNum(77));
}

BB_TEST(core_bignum_compare) {
    CBigNum small(10);
    CBigNum large(11);
    CBigNum negative(-11);
    BB_CHECK(small < large);
    BB_CHECK(small <= large);
    BB_CHECK(large > small);
    BB_CHECK(large >= small);
    BB_CHECK(small != large);
    BB_CHECK(!(small == large));
    BB_CHECK(small <= small);
    BB_CHECK(small >= small);
    BB_CHECK(!(small < small));
    BB_CHECK(small.Compare(large) < 0);
    BB_CHECK(large.Compare(small) > 0);
    BB_CHECK(small.Compare(small) == 0);
    // The sign counts, not the magnitude.
    BB_CHECK(negative < small);
    BB_CHECK(negative < CBigNum(0));
    BB_CHECK(CBigNum(-1) > negative);
}

BB_TEST(core_bignum_hex) {
    CBigNum value;
    BB_CHECK(value.SetHex("ff"));
    BB_CHECK(value.GetUint64() == 255);
    BB_CHECK(value.SetHex("FF"));
    BB_CHECK(value.GetUint64() == 255);
    // Leading zeros are read and not written back.
    BB_CHECK(value.SetHex("000ff"));
    BB_CHECK_EQUAL_STR(value.GetHex(), "ff");
    BB_CHECK(value.SetHex("0"));
    BB_CHECK(value.IsZero());
    BB_CHECK_EQUAL_STR(value.GetHex(), "0");
    BB_CHECK(value.SetHex("0000"));
    BB_CHECK_EQUAL_STR(value.GetHex(), "0");
    BB_CHECK(value.SetHex("100"));
    BB_CHECK_EQUAL_STR(value.GetHex(), "100");
    BB_CHECK(value.GetUint64() == 256);

    std::string wide = "1" + std::string(80, '0');
    BB_CHECK(value.SetHex(wide));
    BB_CHECK_EQUAL_STR(value.GetHex(), wide);

    // Rejected text leaves the previous value in place.
    value.SetUint64(7);
    BB_CHECK(!value.SetHex(""));
    BB_CHECK(!value.SetHex("xyz"));
    BB_CHECK(!value.SetHex("-1"));
    BB_CHECK(!value.SetHex("0x10"));
    BB_CHECK(!value.SetHex("12 "));
    BB_CHECK(value.GetUint64() == 7);
}

BB_TEST(core_bignum_uint256_conversion) {
    const std::string hex = "00112233445566778899aabbccddeeff0123456789abcdef0f1e2d3c4b5a6978";
    uint256 wide = Uint256FromHex(hex);
    CBigNum value;
    value.SetUint256(wide);
    // Both print the most significant digit first; the number drops the
    // leading zeros.
    BB_CHECK_EQUAL_STR(value.GetHex(), hex.substr(2));
    BB_CHECK(value.GetUint256() == wide);
    BB_CHECK(value.GetUint64() == wide.GetLow64());

    CBigNum one;
    one.SetUint256(uint256(1));
    BB_CHECK(one == CBigNum(1));
    BB_CHECK(one.GetUint256() == uint256(1));

    // Byte 31 of the array is the most significant one.
    uint256 top;
    top.begin()[31] = 0x80;
    CBigNum topValue;
    topValue.SetUint256(top);
    CBigNum expected(1);
    expected <<= 255;
    BB_CHECK(topValue == expected);
    BB_CHECK(expected.GetUint256() == top);

    CBigNum zero;
    zero.SetUint256(uint256());
    BB_CHECK(zero.IsZero());
    BB_CHECK(zero.GetUint256().IsNull());
    // A sign set earlier does not survive the assignment.
    CBigNum reused(-4);
    reused.SetUint256(uint256(4));
    BB_CHECK(reused == CBigNum(4));
}

BB_TEST(core_bignum_uint256_saturation) {
    uint256 largest = Uint256FromHex(std::string(64, 'f'));
    CBigNum value;
    value.SetUint256(largest);
    BB_CHECK(value.GetUint256() == largest);

    // 2^256 is the first value that does not fit.
    value += CBigNum(1);
    BB_CHECK_EQUAL_STR(value.GetHex(), "1" + std::string(64, '0'));
    BB_CHECK(value.GetUint256() == largest);
    value <<= 40;
    BB_CHECK(value.GetUint256() == largest);

    BB_CHECK(CBigNum(-1).GetUint256().IsNull());
    BB_CHECK(CBigNum(INT64_LOWEST).GetUint256().IsNull());
}

BB_TEST(core_bignum_compact_small_values) {
    bool ok = false;

    // Zero in several disguises: an empty mantissa, or one whose digits all
    // lie below the unit position.
    const uint32 zeros[] = { 0x00000000, 0x00123456, 0x01003456, 0x02000056, 0x03000000,
                             0x04000000, 0x00923456, 0x01803456, 0x02800056, 0x03800000,
                             0x04800000 };
    for (size_t i = 0; i < sizeof(zeros) / sizeof(zeros[0]); ++i) {
        CBigNum value = FromCompact(zeros[i], &ok);
        BB_CHECK(ok);
        BB_CHECK(value.IsZero());
        BB_CHECK(value.GetCompact() == 0);
    }

    CBigNum value = FromCompact(0x01123456, &ok);
    BB_CHECK(ok);
    BB_CHECK(value == CBigNum(0x12));
    BB_CHECK(value.GetCompact() == 0x01120000);

    value = FromCompact(0x02123456, &ok);
    BB_CHECK(ok);
    BB_CHECK(value == CBigNum(0x1234));
    BB_CHECK(value.GetCompact() == 0x02123400);

    value = FromCompact(0x03123456, &ok);
    BB_CHECK(ok);
    BB_CHECK(value == CBigNum(0x123456));
    BB_CHECK(value.GetCompact() == 0x03123456);

    value = FromCompact(0x04123456, &ok);
    BB_CHECK(ok);
    BB_CHECK(value == CBigNum(0x12345600));
    BB_CHECK(value.GetCompact() == 0x04123456);

    value = FromCompact(0x05009234, &ok);
    BB_CHECK(ok);
    BB_CHECK(value == CBigNum(0x92340000LL));
    BB_CHECK(value.GetCompact() == 0x05009234);

    value = FromCompact(0x20123456, &ok);
    BB_CHECK(ok);
    BB_CHECK_EQUAL_STR(value.GetHex(), "123456" + std::string(58, '0'));
    BB_CHECK(value.GetCompact() == 0x20123456);
}

BB_TEST(core_bignum_compact_sign_bit) {
    bool ok = true;

    // The sign bit with a non-zero mantissa is a negative number.
    CBigNum value = FromCompact(0x01fedcba, &ok);
    BB_CHECK(!ok);
    BB_CHECK(value == CBigNum(-0x7e));
    BB_CHECK(value.GetCompact() == 0x01fe0000);

    value = FromCompact(0x04923456, &ok);
    BB_CHECK(!ok);
    BB_CHECK(value.IsNegative());
    BB_CHECK(value == CBigNum(-0x12345600));
    BB_CHECK(value.GetCompact() == 0x04923456);

    // A magnitude whose top bit would land on the sign position gets one
    // more exponent byte instead.
    BB_CHECK(CBigNum(0x80).GetCompact() == 0x02008000);
    BB_CHECK(CBigNum(0x7f).GetCompact() == 0x017f0000);
    BB_CHECK(CBigNum(0xff).GetCompact() == 0x0200ff00);
    BB_CHECK(CBigNum(0x8000).GetCompact() == 0x03008000);
    BB_CHECK(CBigNum(0x800000).GetCompact() == 0x04008000);
    BB_CHECK(CBigNum(0x7fffff).GetCompact() == 0x037fffff);
    BB_CHECK(CBigNum(-0x80).GetCompact() == 0x02808000);

    value = FromCompact(0x02008000, &ok);
    BB_CHECK(ok);
    BB_CHECK(value == CBigNum(0x80));
    BB_CHECK(CBigNum(0).GetCompact() == 0);
    BB_CHECK(CBigNum(1).GetCompact() == 0x01010000);
}

BB_TEST(core_bignum_compact_overflow) {
    bool ok = true;

    FromCompact(0xff123456, &ok);
    BB_CHECK(!ok);
    FromCompact(0x23000001, &ok);
    BB_CHECK(!ok);

    // A one-byte mantissa may sit as high as byte 31, and no higher.
    CBigNum value = FromCompact(0x220000ff, &ok);
    BB_CHECK(ok);
    BB_CHECK_EQUAL_STR(value.GetUint256().GetHex(), "ff" + std::string(62, '0'));
    FromCompact(0x22000100, &ok);
    BB_CHECK(!ok);

    // The same boundary for a two-byte mantissa.
    value = FromCompact(0x2100ffff, &ok);
    BB_CHECK(ok);
    BB_CHECK_EQUAL_STR(value.GetUint256().GetHex(), "ffff" + std::string(60, '0'));
    BB_CHECK(value.GetCompact() == 0x2100ffff);
    FromCompact(0x21010000, &ok);
    BB_CHECK(!ok);

    // And for the full three bytes.
    value = FromCompact(0x207fffff, &ok);
    BB_CHECK(ok);
    FromCompact(0x217fffff, &ok);
    BB_CHECK(!ok);

    // An overflowing value is still set, as the contract says.
    value = FromCompact(0x21010000, &ok);
    BB_CHECK(!ok);
    BB_CHECK_EQUAL_STR(value.GetHex(), "1" + std::string(64, '0'));
}

BB_TEST(core_bignum_compact_network_limits) {
    bool ok = false;

    // Proof-of-work limit of the main network.
    CBigNum mainLimit = FromCompact(0x1e0fffff, &ok);
    BB_CHECK(ok);
    BB_CHECK(!mainLimit.IsNegative());
    BB_CHECK_EQUAL_STR(mainLimit.GetUint256().GetHex(), "00000fffff" + std::string(54, '0'));
    BB_CHECK_EQUAL_STR(mainLimit.GetHex(), "fffff" + std::string(54, '0'));
    BB_CHECK(mainLimit.GetCompact() == 0x1e0fffff);

    // Proof-of-work limit of the regression network: the largest mantissa
    // at the largest exponent that fits.
    CBigNum regLimit = FromCompact(0x207fffff, &ok);
    BB_CHECK(ok);
    BB_CHECK_EQUAL_STR(regLimit.GetUint256().GetHex(), "7fffff" + std::string(58, '0'));
    BB_CHECK(regLimit.GetCompact() == 0x207fffff);
    BB_CHECK(mainLimit < regLimit);

    // Low bits that the mantissa cannot hold are dropped.
    CBigNum detailed(mainLimit);
    detailed += CBigNum(12345);
    BB_CHECK(detailed.GetCompact() == 0x1e0fffff);
    CBigNum smaller(mainLimit);
    smaller -= CBigNum(1);
    BB_CHECK(smaller.GetCompact() == 0x1e0ffffe);

    // Expanding and compacting again is stable for every normalized value.
    const uint32 stable[] = { 0x1e0fffff, 0x207fffff, 0x1d00ffff, 0x1b0404cb, 0x03123456,
                              0x04123456, 0x05009234, 0x2100ffff };
    for (size_t i = 0; i < sizeof(stable) / sizeof(stable[0]); ++i) {
        BB_CHECK(Recompact(stable[i]) == stable[i]);
    }
}
// rework hd key derivation
// reorder ECDSA nonce handling
// tidy script interpreter stack
// simplify descriptor parse
