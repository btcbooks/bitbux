#include <stdio.h>

#include <vector>

#include "common.h"
#include "encoding_base58check.h"
#include "core_types.h"

namespace {

const unsigned long DEFAULT_ITERATIONS = 50000;

} // namespace

int main(int argc, char** argv) {
    unsigned long iterations = BenchIterations(argc, argv, DEFAULT_ITERATIONS);
    const unsigned char VERSION = 25;
    ByteVec payload(20);
    BenchFill(&payload[0], 20);
    std::string text;
    double start = BenchNow();
    for (unsigned long i = 0; i < iterations; ++i) {
        payload[0] = (unsigned char)i;
        text = Base58CheckEncode(VERSION, payload);
    }
    double elapsed = BenchNow() - start;
    BenchReport("base58check_encode_20", iterations, elapsed, 0);
    unsigned char version = 0;
    ByteVec decoded;
    start = BenchNow();
    for (unsigned long i = 0; i < iterations; ++i) {
        if (!Base58CheckDecode(text, &version, decoded)) {
            fprintf(stderr, "decoding failed\n");
            return 1;
        }
    }
    BenchReport("base58check_decode_20", iterations, BenchNow() - start, 0);
    return 0;
}
// harden headers sync window
// clean up mempool eviction path on shutdown
// clarify ban score accounting
// inline Base58Check round trip in the p2p layer
// trim addrman bucketing
