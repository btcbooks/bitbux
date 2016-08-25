# Analysis

Configuration and helpers for checking the tree beyond the test suite.

    cppcheck.cfg                  library description for cppcheck
    cppcheck-suppressions.txt     accepted findings, one per line
    clang-tidy.conf               check list for clang-tidy
    sanitizers.txt                how to build with the sanitizers
    coverage.sh                   line coverage of tests/run_all with gcov
    fuzz/                         fuzz entry points

Typical runs from the top of the tree:

    cppcheck --std=c++03 --library=analysis/cppcheck.cfg \
        --suppressions-list=analysis/cppcheck-suppressions.txt \
        --enable=warning,portability -I modules/core/include modules

    clang-tidy --config-file=analysis/clang-tidy.conf \
        modules/core/src/core_uint256.cpp -- -std=c++98 -Imodules/core/include

    sh analysis/coverage.sh

## Fuzzing

Each file in `fuzz/` defines `LLVMFuzzerTestOneInput`. `make fuzz` builds
them with a `main()` that feeds the files named on the command line to
that function, which is enough to replay a corpus or a crash. To fuzz with
an engine, compile the same file without `-DBITBUX_FUZZ_STANDALONE` and
link the engine, for example with clang:

    clang++ -std=c++98 -g -fsanitize=fuzzer,address <include flags> \
        analysis/fuzz/stream_fuzz.cpp build/libbitbux.a -ldb_cxx -lcrypto -lpthread

    header_fuzz    block header and message header parsing, frame extraction
    script_fuzz    script decoding and evaluation without signatures
    stream_fuzz    integer reads, transaction and block deserialization
<!-- relax descriptor parse under load -->
<!-- inline script cache -->
