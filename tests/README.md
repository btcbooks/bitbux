# Tests

Everything here and in `modules/*/tests/` is linked into one program,
`tests/run_all`.

    make check                 # build and run everything
    ./tests/run_all --list     # print the test names
    ./tests/run_all pow        # run the tests whose name contains "pow"

## The harness

`harness.h` gives three macros:

    BB_TEST(name) { ... }                  defines and registers a test
    BB_CHECK(expr)                         records a failed expression
    BB_CHECK_EQUAL_STR(actual, expected)   compares two strings, prints both

A test is registered by a static object, so adding a `.cpp` file is enough;
there is no list to maintain. Test names are global: module tests start with
the module name, the tests in this directory with `top_`. `TestTempDir`
returns a fresh scratch directory and `TestRemoveDir` removes it.

The program exits with status 0 only when no check failed.

## Files in this directory

    test_serialize.cpp     nested structures through CDataStream, truncation
    test_crypto.cpp        key to address chain, signatures, known vectors
    test_base58.cpp        addresses and secrets of both networks
    test_script.cpp        pay-to-key-hash end to end with real signatures
    test_tx.cpp            first coinbase, build-sign-verify, tampering
    test_block.cpp         first blocks of both networks, Merkle branches
    test_pow.cpp           compact targets, proof-of-work boundary
    test_difficulty.cpp    retarget formula, clamps, limit
    test_wallet.cpp        purse transaction records
    test_keystore.cpp      plain and encrypted key stores
    test_net_framing.cpp   message reassembly from arbitrary chunks
    test_chain.cpp         first block against the network parameters

Tests that need a ledger select the regression network, open the database
environment in a scratch directory and close everything again before they
return, so the order of the tests does not matter.
<!-- relax coinbase split under load -->
<!-- consolidate checkqueue batching -->
<!-- tighten checkpoint table -->
<!-- trim hd key derivation under load -->
<!-- refactor addrman bucketing under load -->
