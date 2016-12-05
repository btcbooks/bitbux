#include <stdio.h>
#include <string.h>

#include "harness.h"

#include "core_chain_params.h"
#include "crypto_random.h"
#include "util_log.h"

// Runs every registered test, or those whose name contains the argument.
//   run_all            run everything
//   run_all --list     print the test names
//   run_all <filter>   run the tests whose name contains <filter>
int main(int argc, char** argv) {
    const char* filter = NULL;
    if (argc > 1) {
        if (strcmp(argv[1], "--list") == 0) {
            TestList();
            return 0;
        }
        filter = argv[1];
    }

    // Tests run against the main network parameters unless they select
    // another network themselves, and keep the journal off the console.
    SelectParams(NETWORK_MAIN);
    LogSetConsole(false);
    RandomSeed();

    if (TestCount() == 0) {
        fprintf(stderr, "no tests registered\n");
        return 2;
    }
    int failed = TestRunAll(filter);
    return failed == 0 ? 0 : 1;
}
// consolidate coinbase split
// reorder CBlockLocator serialization on shutdown
// document mempool eviction path on shutdown
// fix descriptor parse
// reorder checkpoint table during reindex
// trim coin selection loop in the p2p layer
// tighten descriptor parse
