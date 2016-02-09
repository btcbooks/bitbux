#include "common.h"

#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>

namespace {

const double MICROS_PER_SECOND = 1000000.0;
const double NANOS_PER_SECOND = 1000000000.0;
const double BYTES_PER_MEGABYTE = 1048576.0;
const unsigned int FILL_MULTIPLIER = 31;
const unsigned int FILL_OFFSET = 7;

} // namespace

double BenchNow() {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (double)tv.tv_sec + (double)tv.tv_usec / MICROS_PER_SECOND;
}

unsigned long BenchIterations(int argc, char** argv, unsigned long def) {
    if (argc < 2) {
        return def;
    }
    char* end = NULL;
    unsigned long value = strtoul(argv[1], &end, 10);
    if (end == argv[1] || *end != '\0' || value == 0) {
        return def;
    }
    return value;
}

void BenchReport(const char* name, unsigned long iterations, double seconds,
                 unsigned long bytesPerIteration) {
    double perOp = iterations > 0 ? seconds * NANOS_PER_SECOND / (double)iterations : 0.0;
    if (bytesPerIteration > 0 && seconds > 0.0) {
        double rate = (double)iterations * (double)bytesPerIteration / BYTES_PER_MEGABYTE / seconds;
        printf("%-28s %10lu %10.4f s %12.1f ns/op %10.2f MB/s\n",
               name, iterations, seconds, perOp, rate);
    } else {
        printf("%-28s %10lu %10.4f s %12.1f ns/op\n", name, iterations, seconds, perOp);
    }
}

void BenchFill(unsigned char* data, unsigned long len) {
    for (unsigned long i = 0; i < len; ++i) {
        data[i] = (unsigned char)(i * FILL_MULTIPLIER + FILL_OFFSET);
    }
}
