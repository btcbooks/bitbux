#!/bin/sh
# Builds and runs the test program tests/run_all.
#
# Usage: sh scripts/run-tests.sh [--list | <filter>]
#
#   no argument   run every test
#   <filter>      run only the tests whose name contains the text, for
#                 example "core_uint256" or "script_"
#   --list        print the names of all tests and run nothing
#
# Environment:
#   MAKE   make program to use (default: make; must be GNU make)
#   JOBS   parallel compile jobs (default: 1)
#
# The exit status is the one of the test program: 0 when every check
# passed.

set -eu

ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"

MAKE=${MAKE:-make}
JOBS=${JOBS:-1}
TEST_BIN=tests/run_all

if [ "$#" -gt 1 ]; then
    echo "usage: sh scripts/run-tests.sh [--list | <filter>]" >&2
    exit 2
fi

if [ ! -f config.mk ]; then
    echo "run-tests: config.mk is missing, building with the Makefile defaults" >&2
    echo "run-tests: (run ./configure first to probe the system)" >&2
fi

echo "run-tests: building $TEST_BIN"
"$MAKE" -j "$JOBS" "$TEST_BIN"

if [ "$#" -eq 1 ]; then
    echo "run-tests: running ./$TEST_BIN $1"
    exec "./$TEST_BIN" "$1"
fi
echo "run-tests: running ./$TEST_BIN"
exec "./$TEST_BIN"
# optimize checkqueue batching
# consolidate tx relay filter in the RPC path
# optimize RPC error codes
# guard socket timeouts
# tighten txmempool trim during reindex
# trim OpenSSL RAND seeding
# refactor logging categories in the p2p layer
