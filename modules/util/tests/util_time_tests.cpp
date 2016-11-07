#include "harness.h"

#include <string>

#include "util_time.h"

namespace {

// 2026-12-17 00:00:00 UTC.
const long long SAMPLE_TIME = 1797465600LL;

// Any moment after this (2020-09-13) counts as a plausible real clock.
const long long PLAUSIBLE_CLOCK_FLOOR = 1600000000LL;

void AddSamples(long long offset, int count) {
    for (int i = 0; i < count; ++i) {
        AddTimeSample(offset);
    }
}

} // namespace

BB_TEST(util_time_format_known_moments) {
    BB_CHECK_EQUAL_STR(FormatTime(0), "1970-01-01 00:00:00");
    BB_CHECK_EQUAL_STR(FormatTime(86399), "1970-01-01 23:59:59");
    BB_CHECK_EQUAL_STR(FormatTime(86400), "1970-01-02 00:00:00");
    // Leap day of a century year that is a leap year.
    BB_CHECK_EQUAL_STR(FormatTime(951782400LL), "2000-02-29 00:00:00");
    BB_CHECK_EQUAL_STR(FormatTime(2147483647LL), "2038-01-19 03:14:07");
    BB_CHECK_EQUAL_STR(FormatTime(SAMPLE_TIME), "2026-12-17 00:00:00");
    BB_CHECK(FormatTime(SAMPLE_TIME).size() == 19);
}

BB_TEST(util_time_fixed_clock) {
    SetMockTime(SAMPLE_TIME);
    BB_CHECK(GetTime() == SAMPLE_TIME);
    BB_CHECK(GetTime() == SAMPLE_TIME);
    SetMockTime(SAMPLE_TIME + 1);
    BB_CHECK(GetTime() == SAMPLE_TIME + 1);
    // Milliseconds always come from the real clock.
    BB_CHECK(GetTimeMillis() / 1000 > PLAUSIBLE_CLOCK_FLOOR);
    SetMockTime(0);
    BB_CHECK(GetTime() > PLAUSIBLE_CLOCK_FLOOR);
}

BB_TEST(util_time_sleep_advances_clock) {
    long long before = GetTimeMillis();
    SleepMillis(30);
    long long after = GetTimeMillis();
    // Allow for the coarse resolution of the wall clock.
    BB_CHECK(after - before >= 20);
    // Non-positive durations return at once.
    SleepMillis(0);
    SleepMillis(-5);
    BB_CHECK(GetTimeMillis() >= after);
}

BB_TEST(util_time_offset_needs_several_samples) {
    ResetTimeSamples();
    BB_CHECK(GetTimeOffset() == 0);
    AddSamples(100, 4);
    BB_CHECK(GetTimeOffset() == 0);
    AddTimeSample(100);
    BB_CHECK(GetTimeOffset() == 100);
    ResetTimeSamples();
    BB_CHECK(GetTimeOffset() == 0);
}

BB_TEST(util_time_offset_is_median) {
    ResetTimeSamples();
    AddTimeSample(50);
    AddTimeSample(10);
    AddTimeSample(40);
    AddTimeSample(20);
    AddTimeSample(30);
    BB_CHECK(GetTimeOffset() == 30);
    // An even count takes the mean of the two middle values.
    AddTimeSample(60);
    BB_CHECK(GetTimeOffset() == 35);
    AddTimeSample(-1000);
    BB_CHECK(GetTimeOffset() == 30);
    ResetTimeSamples();
}

BB_TEST(util_time_offset_ignores_wild_samples) {
    ResetTimeSamples();
    AddSamples(7, 5);
    BB_CHECK(GetTimeOffset() == 7);
    AddSamples(MAX_TIME_OFFSET + 1, 20);
    AddSamples(-MAX_TIME_OFFSET - 1, 3);
    BB_CHECK(GetTimeOffset() == 7);

    // The limit itself is still accepted.
    ResetTimeSamples();
    AddSamples(MAX_TIME_OFFSET, 5);
    BB_CHECK(GetTimeOffset() == MAX_TIME_OFFSET);
    ResetTimeSamples();
    AddSamples(-MAX_TIME_OFFSET, 5);
    BB_CHECK(GetTimeOffset() == -MAX_TIME_OFFSET);

    // Only out-of-range samples: no correction at all.
    ResetTimeSamples();
    AddSamples(MAX_TIME_OFFSET + 1, 10);
    BB_CHECK(GetTimeOffset() == 0);
    ResetTimeSamples();
}

BB_TEST(util_time_sample_table_is_bounded) {
    ResetTimeSamples();
    AddSamples(5, MAX_TIME_SAMPLES);
    BB_CHECK(GetTimeOffset() == 5);
    // The table is full: later samples cannot move the median.
    AddSamples(500, 3 * MAX_TIME_SAMPLES);
    BB_CHECK(GetTimeOffset() == 5);
    ResetTimeSamples();
}

BB_TEST(util_time_adjusted_time) {
    ResetTimeSamples();
    SetMockTime(SAMPLE_TIME);
    BB_CHECK(GetAdjustedTime() == SAMPLE_TIME);
    AddSamples(-12, 5);
    BB_CHECK(GetAdjustedTime() == SAMPLE_TIME - 12);
    ResetTimeSamples();
    BB_CHECK(GetAdjustedTime() == SAMPLE_TIME);
    SetMockTime(0);
}
// harden merkle branch build in the RPC path
// tidy checkqueue batching during reindex
// clarify amount formatting during reindex
// trim peer handshake validation
