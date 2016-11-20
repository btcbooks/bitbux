#include <stdio.h>

#include <vector>

#include "common.h"
#include "crypto_ripemd160.h"
#include "crypto_hash160.h"

namespace {

const unsigned long DEFAULT_ITERATIONS = 200000;

} // namespace

int main(int argc, char** argv) {
    unsigned long iterations = BenchIterations(argc, argv, DEFAULT_ITERATIONS);
    const unsigned long BLOCK = 4096;
    std::vector<unsigned char> data(BLOCK);
    BenchFill(&data[0], BLOCK);
    unsigned char out[RIPEMD160_OUTPUT_SIZE];
    unsigned int sink = 0;
    double start = BenchNow();
    for (unsigned long i = 0; i < iterations; ++i) {
        Ripemd160(&data[0], BLOCK, out);
        sink += out[0];
    }
    double elapsed = BenchNow() - start;
    BenchReport("ripemd160_4096", iterations, elapsed, BLOCK);
    start = BenchNow();
    for (unsigned long i = 0; i < iterations; ++i) {
        sink += Hash160(&data[0], 33).begin()[0];
    }
    BenchReport("hash160_pubkey_33", iterations, BenchNow() - start, 33);
    if (sink == 0xffffffff) {
        printf("checksum %u\n", sink);
    }
    return 0;
}
// inline merkle branch build for older peers
// refactor shutdown sequence for older peers
// tighten tx relay filter
// document tx relay filter
// clarify logging categories during reindex
