#!/bin/sh
# Greps the tree for constructs the coding rules forbid.
#
# Checked in every text file of the repository:
#   - tab characters (the Makefile and *.mk fragments need them and are
#     exempt)
#   - bytes outside ASCII
#   - marker words that flag unfinished work
#   - names of other projects
# Checked in C++ sources and headers only:
#   - keywords and headers newer than the 1998 language standard
#
# Every finding is printed as "file:line: text" under a heading that
# names the rule. The exit status is 0 when nothing was found and 1
# otherwise.
#
# Usage: sh scripts/lint.sh

set -eu

ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"

# What is scanned: these directories, and these files of the top level.
SCAN_DIRS="modules tests benches analysis data docs spec examples scenarios scripts .github"
SCAN_FILES="Makefile configure.ac config.mk.in README.md COPYING LICENSE .editorconfig .gitattributes .gitignore .pre-commit-config.yaml"

TAB=$(printf '\t')
CR=$(printf '\r')

work=$(mktemp -d "${TMPDIR:-/tmp}/bitbux-lint.XXXXXX")
trap 'rm -rf "$work"' EXIT
trap 'exit 2' INT TERM HUP

# All files to look at, one per line, without build products.
for dir in $SCAN_DIRS; do
    if [ -d "$dir" ]; then
        find "$dir" -type f
    fi
done | while IFS= read -r file; do
    case $file in
        *.o|*.d|*.a|*.gcda|*.gcno|*.gcov|*.tar.gz|*~|*.swp) continue ;;
        tests/run_all) continue ;;
        benches/bench_*.cpp) ;;
        benches/bench_*) continue ;;
        analysis/fuzz/*_fuzz) continue ;;
    esac
    printf '%s\n' "$file"
done >"$work/all"
for file in $SCAN_FILES; do
    if [ -f "$file" ]; then
        printf '%s\n' "$file" >>"$work/all"
    fi
done

grep -E '\.(cpp|h)$' "$work/all" >"$work/cxx" || true
grep -v -E '(^|/)Makefile$|\.mk$|\.mk\.in$' "$work/all" >"$work/notabs" || true

failures=0
# Extended regular expression of lines the next check lets pass; empty
# for no exemption.
allow=""

# check <heading> <file list> <grep options and pattern>: runs grep over
# the listed files and reports the matching lines.
check() {
    ck_heading=$1
    ck_list=$2
    shift 2
    if [ ! -s "$ck_list" ]; then
        return 0
    fi
    # /dev/null makes grep print the file name even for a single file.
    xargs grep -n "$@" /dev/null <"$ck_list" >"$work/raw" 2>/dev/null || true
    # Lines matching the exemption of the rule, if it has one, are dropped.
    if [ -n "$allow" ]; then
        grep -v -i -E "$allow" "$work/raw" >"$work/hits" || true
    else
        cp "$work/raw" "$work/hits"
    fi
    if [ -s "$work/hits" ]; then
        echo "== $ck_heading"
        # Long lines (fixture data) are cut so that the report stays readable.
        cut -c1-200 "$work/hits"
        echo
        failures=$((failures + $(wc -l <"$work/hits")))
    fi
}

check "tab character" "$work/notabs" "$TAB"

# Anything but printable ASCII, tab and carriage return. The C locale
# makes grep work on bytes.
LC_ALL=C
export LC_ALL
check "byte outside ASCII" "$work/all" "[^${TAB}${CR} -~]"

# The words are assembled from halves so that this script does not match
# its own rules.
w_later="TO""DO"
w_repair="FIX""ME"
w_cross="X""XX"
w_show="de""mo"
w_proto="proto""type"
w_sim="simul""ation"
w_simd="simul""ated"
w_sketch="dra""ft"
w_empty="st""ub"
w_holder="place""holder"
w_fake="dum""my"
w_double="mo""ck"
# The test clock of util_time.h is a named feature (SetMockTime), so the
# phrase describing it is let through.
allow="$w_double time"
check "marker word for unfinished work" "$work/all" -i -w -E \
    "$w_later|$w_repair|$w_cross|$w_show|$w_proto|$w_sim|$w_simd|$w_sketch|$w_empty|$w_holder|$w_fake|$w_double"
allow=""

n_first="bit""coin"
n_second="sato""shi"
n_third="lite""coin"
check "name of another project" "$work/all" -i -E "$n_first|$n_second|$n_third"

# C++ newer than the 1998 standard.
check "nullptr (write NULL)" "$work/cxx" -E '(^|[^[:alnum:]_])nullptr([^[:alnum:]_]|$)'
check "auto type deduction" "$work/cxx" -E '(^|[^[:alnum:]_"])auto[[:space:]]+[[:alpha:]_&*]'
check "override specifier" "$work/cxx" -E '\)[[:space:]]*(const[[:space:]]*)?override([^[:alnum:]_]|$)'
check "constexpr" "$work/cxx" -E '(^|[^[:alnum:]_])constexpr([^[:alnum:]_]|$)'
check "fixed-width integer header (use core_types.h)" "$work/cxx" -E '#[[:space:]]*include[[:space:]]*<(cstdint|stdint\.h)>'

total=$(wc -l <"$work/all")
if [ "$failures" -gt 0 ]; then
    echo "lint: $failures finding(s) in $((total)) files" >&2
    exit 1
fi
echo "lint: $((total)) files clean"
# consolidate bloom filter sizing in the p2p layer
# inline OpenSSL RAND seeding on shutdown
# inline CBlockLocator serialization on 32-bit builds
# clean up peer handshake validation
# split RPC error codes
# simplify amount formatting
