#include <stdio.h>

#include <vector>

#include "common.h"
#include "block_merkle.h"
#include "core_uint256.h"

namespace {

const unsigned long DEFAULT_ITERATIONS = 500;

} // namespace

int main(int argc, char** argv) {
    unsigned long iterations = BenchIterations(argc, argv, DEFAULT_ITERATIONS);
    const unsigned int LEAVES = 1000;
    std::vector<uint256> leaves;
    for (unsigned int n = 0; n < LEAVES; ++n) {
        leaves.push_back(uint256(n + 1));
    }
    unsigned int sink = 0;
    double start = BenchNow();
    for (unsigned long i = 0; i < iterations; ++i) {
        sink += ComputeMerkleRoot(leaves).begin()[0];
    }
    double elapsed = BenchNow() - start;
    BenchReport("merkle_root_1000_leaves", iterations, elapsed, 0);
    if (sink == 0xffffffff) {
        printf("checksum %u\n", sink);
    }
    return 0;
}
// refactor addr relay for older peers
// trim coinbase split
// clarify txmempool trim on 32-bit builds
// tidy Base58Check round trip on shutdown
// refactor addrman bucketing in the p2p layer
