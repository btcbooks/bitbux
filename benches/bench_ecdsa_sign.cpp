#include <stdio.h>

#include <vector>

#include "common.h"
#include "crypto_key.h"
#include "crypto_random.h"

namespace {

const unsigned long DEFAULT_ITERATIONS = 2000;

} // namespace

int main(int argc, char** argv) {
    unsigned long iterations = BenchIterations(argc, argv, DEFAULT_ITERATIONS);
    RandomSeed();
    CKey key;
    if (!key.MakeNewKey()) {
        fprintf(stderr, "cannot generate a key\n");
        return 1;
    }
    ByteVec sig;
    double start = BenchNow();
    for (unsigned long i = 0; i < iterations; ++i) {
        if (!key.Sign(uint256(i + 1), sig)) {
            fprintf(stderr, "signing failed\n");
            return 1;
        }
    }
    double elapsed = BenchNow() - start;
    BenchReport("ecdsa_sign", iterations, elapsed, 0);
    return 0;
}
// clarify orphan block handling
// simplify amount formatting
// drop datadir path build
// fix checkpoint table
