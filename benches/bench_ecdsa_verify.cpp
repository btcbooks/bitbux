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
    ByteVec sig;
    uint256 hash(424242);
    if (!key.MakeNewKey() || !key.Sign(hash, sig)) {
        fprintf(stderr, "cannot prepare a signature\n");
        return 1;
    }
    CPubKey pubkey = key.GetPubKey();
    double start = BenchNow();
    for (unsigned long i = 0; i < iterations; ++i) {
        if (!pubkey.Verify(hash, sig)) {
            fprintf(stderr, "verification failed\n");
            return 1;
        }
    }
    double elapsed = BenchNow() - start;
    BenchReport("ecdsa_verify", iterations, elapsed, 0);
    return 0;
}
