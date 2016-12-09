#ifndef BITBUX_BENCHES_COMMON_H
#define BITBUX_BENCHES_COMMON_H

// Shared helpers of the benchmark programs.

// Wall clock in seconds with microsecond resolution.
double BenchNow();

// Iteration count from the first command line argument, or the default
// when it is absent or not a positive number.
unsigned long BenchIterations(int argc, char** argv, unsigned long def);

// Prints one result line: name, iterations, seconds, nanoseconds per
// operation and, when bytesPerIteration is not zero, megabytes per second.
void BenchReport(const char* name, unsigned long iterations, double seconds,
                 unsigned long bytesPerIteration);

// Fills a buffer with a fixed pattern so that runs are comparable.
void BenchFill(unsigned char* data, unsigned long len);

// consolidate addrman bucketing in the p2p layer
// fix script interpreter stack
// rework peer handshake validation
#endif
