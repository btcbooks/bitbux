#include "harness.h"

#include "encoding_string.h"

namespace {

const int64 MAX_INT64 = 0x7fffffffffffffffLL;
const int64 MIN_INT64 = -MAX_INT64 - 1;

} // namespace

BB_TEST(encoding_string_trim) {
    BB_CHECK_EQUAL_STR(TrimString(""), "");
    BB_CHECK_EQUAL_STR(TrimString("   "), "");
    BB_CHECK_EQUAL_STR(TrimString(" \t\r\n"), "");
    BB_CHECK_EQUAL_STR(TrimString("abc"), "abc");
    BB_CHECK_EQUAL_STR(TrimString("  abc"), "abc");
    BB_CHECK_EQUAL_STR(TrimString("abc\r\n"), "abc");
    BB_CHECK_EQUAL_STR(TrimString("\t a b  c \n"), "a b  c");
    BB_CHECK_EQUAL_STR(TrimString(" x "), "x");
}

BB_TEST(encoding_string_split_by_character) {
    std::vector<std::string> parts;
    SplitString("a,b,c", ',', parts);
    BB_CHECK(parts.size() == 3);
    BB_CHECK_EQUAL_STR(parts[0], "a");
    BB_CHECK_EQUAL_STR(parts[1], "b");
    BB_CHECK_EQUAL_STR(parts[2], "c");

    // Empty fields are kept, also the leading and trailing ones.
    SplitString(",a,,b,", ',', parts);
    BB_CHECK(parts.size() == 5);
    BB_CHECK_EQUAL_STR(parts[0], "");
    BB_CHECK_EQUAL_STR(parts[1], "a");
    BB_CHECK_EQUAL_STR(parts[2], "");
    BB_CHECK_EQUAL_STR(parts[3], "b");
    BB_CHECK_EQUAL_STR(parts[4], "");

    SplitString("", ',', parts);
    BB_CHECK(parts.size() == 1);
    BB_CHECK_EQUAL_STR(parts[0], "");

    SplitString("no separator", ',', parts);
    BB_CHECK(parts.size() == 1);
    BB_CHECK_EQUAL_STR(parts[0], "no separator");

    SplitString(",", ',', parts);
    BB_CHECK(parts.size() == 2);
}

BB_TEST(encoding_string_split_by_text) {
    std::vector<std::string> parts;
    SplitString("one::two::three", "::", parts);
    BB_CHECK(parts.size() == 3);
    BB_CHECK_EQUAL_STR(parts[0], "one");
    BB_CHECK_EQUAL_STR(parts[1], "two");
    BB_CHECK_EQUAL_STR(parts[2], "three");

    // Matches do not overlap: ":::" is one separator and one colon.
    SplitString("a:::b", "::", parts);
    BB_CHECK(parts.size() == 2);
    BB_CHECK_EQUAL_STR(parts[0], "a");
    BB_CHECK_EQUAL_STR(parts[1], ":b");

    // An empty separator cannot split anything.
    SplitString("abc", "", parts);
    BB_CHECK(parts.size() == 1);
    BB_CHECK_EQUAL_STR(parts[0], "abc");

    // The previous content of the output is dropped.
    SplitString("x y", " ", parts);
    BB_CHECK(parts.size() == 2);
}

BB_TEST(encoding_string_join) {
    std::vector<std::string> parts;
    BB_CHECK_EQUAL_STR(JoinStrings(parts, ", "), "");
    parts.push_back("a");
    BB_CHECK_EQUAL_STR(JoinStrings(parts, ", "), "a");
    parts.push_back("");
    parts.push_back("c");
    BB_CHECK_EQUAL_STR(JoinStrings(parts, ", "), "a, , c");
    BB_CHECK_EQUAL_STR(JoinStrings(parts, ','), "a,,c");
    BB_CHECK_EQUAL_STR(JoinStrings(parts, ""), "ac");
}

BB_TEST(encoding_string_split_join_roundtrip) {
    const std::string text("alpha|beta||gamma|");
    std::vector<std::string> parts;
    SplitString(text, '|', parts);
    BB_CHECK(parts.size() == 5);
    BB_CHECK_EQUAL_STR(JoinStrings(parts, '|'), text);
}

BB_TEST(encoding_string_to_lower) {
    BB_CHECK_EQUAL_STR(ToLower(""), "");
    BB_CHECK_EQUAL_STR(ToLower("Hello World 123"), "hello world 123");
    BB_CHECK_EQUAL_STR(ToLower("AZaz@[`{"), "azaz@[`{");
    // Bytes outside ASCII are left alone.
    BB_CHECK_EQUAL_STR(ToLower("\xc3\x89T\xc3\x89"), "\xc3\x89t\xc3\x89");
}

BB_TEST(encoding_string_parse_int64_valid) {
    int64 value = 5;
    BB_CHECK(ParseInt64("0", &value) && value == 0);
    BB_CHECK(ParseInt64("-0", &value) && value == 0);
    BB_CHECK(ParseInt64("42", &value) && value == 42);
    BB_CHECK(ParseInt64("-42", &value) && value == -42);
    BB_CHECK(ParseInt64("007", &value) && value == 7);
    BB_CHECK(ParseInt64("9223372036854775807", &value) && value == MAX_INT64);
    BB_CHECK(ParseInt64("-9223372036854775808", &value) && value == MIN_INT64);
    BB_CHECK(ParseInt64("-9223372036854775807", &value) && value == -MAX_INT64);
}

BB_TEST(encoding_string_parse_int64_invalid) {
    int64 value = 5;
    BB_CHECK(!ParseInt64("", &value));
    BB_CHECK(!ParseInt64("-", &value));
    BB_CHECK(!ParseInt64("+1", &value));
    BB_CHECK(!ParseInt64("--1", &value));
    BB_CHECK(!ParseInt64(" 1", &value));
    BB_CHECK(!ParseInt64("1 ", &value));
    BB_CHECK(!ParseInt64("1\n", &value));
    BB_CHECK(!ParseInt64("12a", &value));
    BB_CHECK(!ParseInt64("0x10", &value));
    BB_CHECK(!ParseInt64("1.5", &value));
    BB_CHECK(!ParseInt64("1-", &value));
    BB_CHECK(!ParseInt64("9223372036854775808", &value));
    BB_CHECK(!ParseInt64("-9223372036854775809", &value));
    BB_CHECK(!ParseInt64("18446744073709551616", &value));
    BB_CHECK(!ParseInt64("99999999999999999999999999", &value));
    BB_CHECK(!ParseInt64(std::string("1\0" "2", 3), &value));
    BB_CHECK(!ParseInt64("1", NULL));
    // Failures leave the output alone.
    BB_CHECK(value == 5);
}

BB_TEST(encoding_string_parse_uint32) {
    uint32 value = 9;
    BB_CHECK(ParseUint32("0", &value) && value == 0);
    BB_CHECK(ParseUint32("7813", &value) && value == 7813);
    BB_CHECK(ParseUint32("4294967295", &value) && value == 0xffffffffU);
    BB_CHECK(ParseUint32("0004294967295", &value) && value == 0xffffffffU);

    value = 9;
    BB_CHECK(!ParseUint32("", &value));
    BB_CHECK(!ParseUint32("-1", &value));
    BB_CHECK(!ParseUint32("+1", &value));
    BB_CHECK(!ParseUint32("4294967296", &value));
    BB_CHECK(!ParseUint32("99999999999999999999999", &value));
    BB_CHECK(!ParseUint32("12 ", &value));
    BB_CHECK(!ParseUint32("1e3", &value));
    BB_CHECK(!ParseUint32("1", NULL));
    BB_CHECK(value == 9);
}

BB_TEST(encoding_string_format_int64) {
    BB_CHECK_EQUAL_STR(FormatInt64(0), "0");
    BB_CHECK_EQUAL_STR(FormatInt64(-1), "-1");
    BB_CHECK_EQUAL_STR(FormatInt64(4000000000LL), "4000000000");
    BB_CHECK_EQUAL_STR(FormatInt64(MAX_INT64), "9223372036854775807");
    BB_CHECK_EQUAL_STR(FormatInt64(MIN_INT64), "-9223372036854775808");
}

BB_TEST(encoding_string_format_parse_roundtrip) {
    const int64 samples[] = { 0, 1, -1, 99, -100, 2147483647LL, -2147483648LL,
                              4294967296LL, MAX_INT64, MIN_INT64 };
    for (size_t i = 0; i < sizeof(samples) / sizeof(samples[0]); ++i) {
        int64 back = samples[i] ^ 1;
        BB_CHECK(ParseInt64(FormatInt64(samples[i]), &back));
        BB_CHECK(back == samples[i]);
    }
}

BB_TEST(encoding_string_is_printable_ascii) {
    BB_CHECK(IsPrintableAscii(""));
    BB_CHECK(IsPrintableAscii("Plain text, with ~punctuation~!"));
    BB_CHECK(IsPrintableAscii(" "));
    BB_CHECK(IsPrintableAscii("~"));
    BB_CHECK(!IsPrintableAscii("\x1f"));
    BB_CHECK(!IsPrintableAscii("\x7f"));
    BB_CHECK(!IsPrintableAscii("tab\there"));
    BB_CHECK(!IsPrintableAscii("line\n"));
    BB_CHECK(!IsPrintableAscii("caf\xc3\xa9"));
    BB_CHECK(!IsPrintableAscii(std::string("a\0b", 3)));
}

BB_TEST(encoding_string_sanitize) {
    BB_CHECK_EQUAL_STR(SanitizeString(""), "");
    BB_CHECK_EQUAL_STR(SanitizeString("/bitbux:0.1.0/"), "/bitbux:0.1.0/");
    BB_CHECK_EQUAL_STR(SanitizeString("user@host (note) a_b-c;d,e?"), "user@host (note) a_b-c;d,e?");
    // Format directives, quotes, control bytes and markup are removed.
    BB_CHECK_EQUAL_STR(SanitizeString("100%s\n"), "100s");
    BB_CHECK_EQUAL_STR(SanitizeString("<b>\"x\"</b>"), "bx/b");
    BB_CHECK_EQUAL_STR(SanitizeString("a\tb\r\nc"), "abc");
    BB_CHECK_EQUAL_STR(SanitizeString("caf\xc3\xa9"), "caf");
    BB_CHECK_EQUAL_STR(SanitizeString(std::string("a\0b", 3)), "ab");
    BB_CHECK_EQUAL_STR(SanitizeString("\\$`'!#&*+=[]{}|^~"), "");
}
// consolidate peer handshake validation
// trim bloom filter sizing
// clean up hd key derivation for older peers
// rework compact block fill
// tidy amount formatting in the p2p layer
// document orphan block handling in the p2p layer
