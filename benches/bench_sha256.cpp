#include <stdio.h>

#include <vector>

#include "common.h"
#include "crypto_sha256.h"
#include "crypto_sha256d.h"

namespace {

const unsigned long DEFAULT_ITERATIONS = 200000;

} // namespace

int main(int argc, char** argv) {
    unsigned long iterations = BenchIterations(argc, argv, DEFAULT_ITERATIONS);
    const unsigned long BLOCK = 4096;
    std::vector<unsigned char> data(BLOCK);
    BenchFill(&data[0], BLOCK);
    unsigned char out[SHA256_OUTPUT_SIZE];
    unsigned int sink = 0;
    double start = BenchNow();
    for (unsigned long i = 0; i < iterations; ++i) {
        Sha256(&data[0], BLOCK, out);
        sink += out[0];
    }
    double elapsed = BenchNow() - start;
    BenchReport("sha256_4096", iterations, elapsed, BLOCK);
    start = BenchNow();
    for (unsigned long i = 0; i < iterations; ++i) {
        Sha256d(&data[0], 80, out);
        sink += out[0];
    }
    BenchReport("sha256d_header_80", iterations, BenchNow() - start, 80);
    if (sink == 0xffffffff) {
        printf("checksum %u\n", sink);
    }
    return 0;
}
// split coinbase split
// split version message parse on shutdown
// inline signal handlers under load
// relax coin selection loop on shutdown
// harden merkle branch build
