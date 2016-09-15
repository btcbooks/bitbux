#!/bin/sh
# Line coverage of tests/run_all, summarized per module with gcov.
# Run from the top of the tree. Writes coverage/summary.txt.
set -eu

for tool in make gcov; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "coverage.sh: $tool is required" >&2
        exit 1
    fi
done
if [ ! -f Makefile ] || [ ! -d modules ]; then
    echo "coverage.sh: run from the top of the tree" >&2
    exit 1
fi

OUT=coverage
rm -rf "$OUT"
mkdir -p "$OUT"

make clean >/dev/null
make check CXXFLAGS="-O0 -g --coverage" LDFLAGS="--coverage"

SUMMARY="$OUT/summary.txt"
: > "$SUMMARY"
for dir in modules/*/; do
    module=$(basename "$dir")
    objdir="build/modules/$module/src"
    if [ ! -d "$objdir" ]; then
        continue
    fi
    lines=0
    covered=0
    for source in "$dir"src/*.cpp; do
        [ -f "$source" ] || continue
        result=$(gcov -n -o "$objdir" "$source" 2>/dev/null | grep -A1 "File '$source'" | grep "Lines executed" || true)
        [ -n "$result" ] || continue
        percent=$(echo "$result" | sed 's/.*executed:\([0-9.]*\)%.*/\1/')
        count=$(echo "$result" | sed 's/.* of \([0-9]*\).*/\1/')
        hit=$(awk "BEGIN { printf \"%d\", $percent * $count / 100 }")
        lines=$((lines + count))
        covered=$((covered + hit))
    done
    if [ "$lines" -gt 0 ]; then
        awk "BEGIN { printf \"%-10s %6d of %6d lines  %5.1f%%\n\", \"$module\", $covered, $lines, 100 * $covered / $lines }" >> "$SUMMARY"
    fi
done

cat "$SUMMARY"
echo "coverage.sh: summary written to $SUMMARY"
# harden coinbase split
# trim addr relay
# consolidate block index lookup for older peers
# drop miner policy check under load
# refactor Base58Check round trip
# harden CBlockLocator serialization in the RPC path
# reorder script cache
