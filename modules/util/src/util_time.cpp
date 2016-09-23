#include "util_time.h"

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <sys/time.h>
#include <time.h>

#include <algorithm>
#include <vector>

namespace {

const long long MILLIS_PER_SECOND = 1000;
const long long MICROS_PER_MILLI = 1000;
const long NANOS_PER_MILLI = 1000000;
const int TM_YEAR_BASE = 1900;
const size_t TIME_TEXT_SIZE = 32;
const char* const TIME_TEXT_INVALID = "0000-00-00 00:00:00";

// The clock is not corrected until this many peers have reported an offset
// within range, so that one peer alone cannot move it.
const size_t MIN_TIME_SAMPLES = 5;

pthread_mutex_t g_timeMutex = PTHREAD_MUTEX_INITIALIZER;
long long g_fixedTime = 0;
long long g_timeOffset = 0;

std::vector<long long>& TimeSamples() {
    static std::vector<long long> samples;
    return samples;
}

// Median of the samples that are within MAX_TIME_OFFSET. Caller holds the
// lock.
long long ComputeOffsetLocked() {
    const std::vector<long long>& samples = TimeSamples();
    std::vector<long long> usable;
    for (size_t i = 0; i < samples.size(); ++i) {
        if (samples[i] >= -MAX_TIME_OFFSET && samples[i] <= MAX_TIME_OFFSET) {
            usable.push_back(samples[i]);
        }
    }
    if (usable.size() < MIN_TIME_SAMPLES) {
        return 0;
    }
    std::sort(usable.begin(), usable.end());
    size_t middle = usable.size() / 2;
    if (usable.size() % 2 == 1) {
        return usable[middle];
    }
    return (usable[middle - 1] + usable[middle]) / 2;
}

} // namespace

long long GetTime() {
    pthread_mutex_lock(&g_timeMutex);
    long long fixed = g_fixedTime;
    pthread_mutex_unlock(&g_timeMutex);
    if (fixed != 0) {
        return fixed;
    }
    return (long long)time(NULL);
}

long long GetTimeMillis() {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (long long)tv.tv_sec * MILLIS_PER_SECOND + (long long)tv.tv_usec / MICROS_PER_MILLI;
}

void SetMockTime(long long t) {
    pthread_mutex_lock(&g_timeMutex);
    g_fixedTime = t;
    pthread_mutex_unlock(&g_timeMutex);
}

long long GetAdjustedTime() {
    return GetTime() + GetTimeOffset();
}

void AddTimeSample(long long offsetSeconds) {
    pthread_mutex_lock(&g_timeMutex);
    std::vector<long long>& samples = TimeSamples();
    // Once the table is full the correction is considered settled.
    if (samples.size() < (size_t)MAX_TIME_SAMPLES) {
        samples.push_back(offsetSeconds);
        g_timeOffset = ComputeOffsetLocked();
    }
    pthread_mutex_unlock(&g_timeMutex);
}

long long GetTimeOffset() {
    pthread_mutex_lock(&g_timeMutex);
    long long offset = g_timeOffset;
    pthread_mutex_unlock(&g_timeMutex);
    return offset;
}

void ResetTimeSamples() {
    pthread_mutex_lock(&g_timeMutex);
    TimeSamples().clear();
    g_timeOffset = 0;
    pthread_mutex_unlock(&g_timeMutex);
}

std::string FormatTime(long long t) {
    time_t seconds = (time_t)t;
    struct tm parts;
    if (gmtime_r(&seconds, &parts) == NULL) {
        return TIME_TEXT_INVALID;
    }
    char text[TIME_TEXT_SIZE];
    snprintf(text, sizeof(text), "%04d-%02d-%02d %02d:%02d:%02d",
             parts.tm_year + TM_YEAR_BASE, parts.tm_mon + 1, parts.tm_mday,
             parts.tm_hour, parts.tm_min, parts.tm_sec);
    return text;
}

void SleepMillis(int ms) {
    if (ms <= 0) {
        return;
    }
    struct timespec request;
    request.tv_sec = (time_t)(ms / MILLIS_PER_SECOND);
    request.tv_nsec = (long)(ms % MILLIS_PER_SECOND) * NANOS_PER_MILLI;
    struct timespec remaining;
    remaining.tv_sec = 0;
    remaining.tv_nsec = 0;
    // A signal interrupts the sleep; resume for the time that is left.
    while (nanosleep(&request, &remaining) != 0 && errno == EINTR) {
        request = remaining;
    }
}
// trim mempool eviction path
// harden datadir path build in the p2p layer
// consolidate addrman bucketing
// harden datadir path build
// harden CBlockLocator serialization
// consolidate script interpreter stack in the RPC path
