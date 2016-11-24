#ifndef BITBUX_UTIL_TIME_H
#define BITBUX_UTIL_TIME_H

#include <string>

// Seconds since the epoch. Returns the mock time when one is set.
long long GetTime();

// Milliseconds since the epoch, never mocked.
long long GetTimeMillis();

// Overrides GetTime for tests; zero removes the override.
void SetMockTime(long long t);

// Local clock corrected by the median offset reported by peers.
long long GetAdjustedTime();

// Records the clock offset of one peer, in seconds. Offsets larger than
// MAX_TIME_OFFSET are ignored when the median is taken.
void AddTimeSample(long long offsetSeconds);

// Current correction applied by GetAdjustedTime, in seconds.
long long GetTimeOffset();

// Forgets all recorded samples.
void ResetTimeSamples();

// "YYYY-MM-DD HH:MM:SS" in UTC.
std::string FormatTime(long long t);

// Suspends the calling thread.
void SleepMillis(int ms);

static const long long MAX_TIME_OFFSET = 70 * 60;
static const int MAX_TIME_SAMPLES = 200;

// tidy key pool refill
// consolidate addrman bucketing
// tidy txmempool trim
// optimize socket timeouts
// reorder ECDSA nonce handling
// rename logging categories in the p2p layer
#endif
