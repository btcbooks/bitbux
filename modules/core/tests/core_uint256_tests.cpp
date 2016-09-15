#include "harness.h"

#include <string>

#include "core_uint256.h"

namespace {

const char* const SAMPLE_HEX_256 =
    "00112233445566778899aabbccddeeff0123456789abcdef0f1e2d3c4b5a6978";
const char* const SAMPLE_HEX_160 = "00112233445566778899aabbccddeeff01234567";

} // namespace

BB_TEST(core_uint256_default_is_null) {
    uint256 value;
    BB_CHECK(value.IsNull());
    BB_CHECK(value.size() == 32);
    BB_CHECK_EQUAL_STR(value.GetHex(), std::string(64, '0'));
    BB_CHECK(value.GetLow64() == 0);

    value.begin()[17] = 1;
    BB_CHECK(!value.IsNull());
    value.SetNull();
    BB_CHECK(value.IsNull());
}

BB_TEST(core_uint256_from_low_word) {
    uint256 one(1);
    BB_CHECK(!one.IsNull());
    BB_CHECK(one.begin()[0] == 1);
    BB_CHECK_EQUAL_STR(one.GetHex(), std::string(63, '0') + "1");
    BB_CHECK(one.GetLow64() == 1);

    // The low word occupies the first eight bytes, least significant first.
    uint256 word(0x0123456789abcdefULL);
    BB_CHECK(word.begin()[0] == 0xef);
    BB_CHECK(word.begin()[7] == 0x01);
    BB_CHECK(word.begin()[8] == 0x00);
    BB_CHECK_EQUAL_STR(word.GetHex(), std::string(48, '0') + "0123456789abcdef");
    BB_CHECK(word.GetLow64() == 0x0123456789abcdefULL);

    uint256 all(0xffffffffffffffffULL);
    BB_CHECK(all.GetLow64() == 0xffffffffffffffffULL);
    BB_CHECK_EQUAL_STR(all.GetHex(), std::string(48, '0') + std::string(16, 'f'));
    BB_CHECK(uint256(0).IsNull());
}

BB_TEST(core_uint256_hex_roundtrip) {
    uint256 value;
    BB_CHECK(value.SetHex(SAMPLE_HEX_256));
    BB_CHECK_EQUAL_STR(value.GetHex(), SAMPLE_HEX_256);
    // The first hex pair is the most significant byte, stored last.
    BB_CHECK(value.begin()[31] == 0x00);
    BB_CHECK(value.begin()[30] == 0x11);
    BB_CHECK(value.begin()[0] == 0x78);
    BB_CHECK(value.begin()[1] == 0x69);
    BB_CHECK(value.GetLow64() == 0x0f1e2d3c4b5a6978ULL);

    // Capital digits are read, small ones are written.
    uint256 upper;
    BB_CHECK(upper.SetHex("00112233445566778899AABBCCDDEEFF0123456789ABCDEF0F1E2D3C4B5A6978"));
    BB_CHECK(upper == value);
    BB_CHECK_EQUAL_STR(upper.GetHex(), SAMPLE_HEX_256);

    uint256 top;
    BB_CHECK(top.SetHex("80" + std::string(62, '0')));
    BB_CHECK(top.begin()[31] == 0x80);
    BB_CHECK(top.GetLow64() == 0);

    uint256 full;
    BB_CHECK(full.SetHex(std::string(64, 'f')));
    for (unsigned int i = 0; i < full.size(); ++i) {
        BB_CHECK(full.begin()[i] == 0xff);
    }
}

BB_TEST(core_uint256_short_hex_is_a_number) {
    uint256 value;
    BB_CHECK(value.SetHex("ff"));
    BB_CHECK(value == uint256(255));
    BB_CHECK(value.SetHex("f"));
    BB_CHECK(value == uint256(15));
    // An odd number of digits: the first one is a lone high nibble.
    BB_CHECK(value.SetHex("abc"));
    BB_CHECK(value == uint256(0xabc));
    BB_CHECK(value.SetHex("0"));
    BB_CHECK(value.IsNull());
    BB_CHECK(value.SetHex(std::string(63, '0') + "7"));
    BB_CHECK(value == uint256(7));
}

BB_TEST(core_uint256_malformed_hex) {
    const std::string bad[] = {
        std::string(),
        std::string(65, '1'),
        std::string("xyz"),
        std::string("0x12"),
        std::string(" 12"),
        std::string("12 "),
        std::string("-1"),
        std::string(63, 'a') + "g"
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i) {
        uint256 value(99);
        BB_CHECK(!value.SetHex(bad[i]));
        // A rejected text leaves the null value behind.
        BB_CHECK(value.IsNull());
        BB_CHECK(Uint256FromHex(bad[i]).IsNull());
    }
    BB_CHECK(Uint256FromHex(SAMPLE_HEX_256).GetHex() == SAMPLE_HEX_256);
}

BB_TEST(core_uint256_compare_is_numeric) {
    // The last byte weighs most: a single high bit beats a full low byte.
    uint256 high;
    high.begin()[31] = 1;
    uint256 low;
    low.begin()[0] = 0xff;
    BB_CHECK(high > low);
    BB_CHECK(low < high);
    BB_CHECK(high >= low);
    BB_CHECK(low <= high);
    BB_CHECK(high != low);
    BB_CHECK(!(high == low));
    BB_CHECK(high.Compare(low) > 0);
    BB_CHECK(low.Compare(high) < 0);

    // Neighbouring bytes: 0x0100 is larger than 0x00ff.
    BB_CHECK(uint256(0x0100) > uint256(0x00ff));
    BB_CHECK(uint256(2) > uint256(1));
    BB_CHECK(uint256(1) > uint256(0));
    BB_CHECK(!(uint256(1) < uint256(1)));
    BB_CHECK(!(uint256(1) > uint256(1)));
    BB_CHECK(uint256(1) <= uint256(1));
    BB_CHECK(uint256(1) >= uint256(1));
    BB_CHECK(uint256(1) == uint256(1));
    BB_CHECK(uint256(1).Compare(uint256(1)) == 0);

    // A value just below a target passes the proof-of-work style test.
    uint256 target = Uint256FromHex("00000fffff" + std::string(54, '0'));
    uint256 below = Uint256FromHex("00000ffffe" + std::string(54, 'f'));
    uint256 above = Uint256FromHex("0000100000" + std::string(54, '0'));
    BB_CHECK(below <= target);
    BB_CHECK(target <= target);
    BB_CHECK(!(above <= target));

    uint256 largest = Uint256FromHex(std::string(64, 'f'));
    BB_CHECK(largest > high);
    BB_CHECK(uint256() < largest);
}

BB_TEST(core_uint160_basics) {
    uint160 value;
    BB_CHECK(value.IsNull());
    BB_CHECK(value.size() == 20);
    BB_CHECK_EQUAL_STR(value.GetHex(), std::string(40, '0'));

    BB_CHECK(value.SetHex(SAMPLE_HEX_160));
    BB_CHECK(!value.IsNull());
    BB_CHECK_EQUAL_STR(value.GetHex(), SAMPLE_HEX_160);
    BB_CHECK(value.begin()[19] == 0x00);
    BB_CHECK(value.begin()[18] == 0x11);
    BB_CHECK(value.begin()[0] == 0x67);
    BB_CHECK(Uint160FromHex(SAMPLE_HEX_160) == value);

    // One digit more than the width does not fit.
    BB_CHECK(!value.SetHex(std::string(41, '1')));
    BB_CHECK(value.IsNull());
    BB_CHECK(!value.SetHex(""));
    BB_CHECK(!value.SetHex("zz"));
    BB_CHECK(Uint160FromHex("nothex").IsNull());
    BB_CHECK(value.SetHex(std::string(40, 'f')));
    value.SetNull();
    BB_CHECK(value.IsNull());
}

BB_TEST(core_uint160_compare) {
    uint160 high;
    high.begin()[19] = 1;
    uint160 low;
    low.begin()[0] = 0xff;
    BB_CHECK(low < high);
    BB_CHECK(!(high < low));
    BB_CHECK(high != low);
    BB_CHECK(high.Compare(low) > 0);
    BB_CHECK(low.Compare(high) < 0);
    BB_CHECK(high.Compare(high) == 0);
    BB_CHECK(high == high);
    BB_CHECK(!(high < high));
    BB_CHECK(Uint160FromHex("01") < Uint160FromHex("02"));
    BB_CHECK(Uint160FromHex("ff") < Uint160FromHex("0100"));
}
// inline lock ordering in net
// rework block index lookup under load
