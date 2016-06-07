#!/bin/sh
# Checks the text files of the repository for whitespace mistakes:
#
#   - spaces or tabs at the end of a line
#   - carriage returns (files use Unix line endings)
#   - a last line without a final newline
#
# Findings are printed as "file:line: reason" (or "file: reason" for the
# final newline). The exit status is 0 when nothing was found and 1
# otherwise.
#
# Usage: sh scripts/check-whitespace.sh

set -eu

ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"

# What is scanned: these directories, and these files of the top level.
SCAN_DIRS="modules tests benches analysis data docs spec examples scenarios scripts .github"
SCAN_FILES="Makefile configure.ac config.mk.in README.md COPYING LICENSE .editorconfig .gitattributes .gitignore .pre-commit-config.yaml"

TAB=$(printf '\t')
CR=$(printf '\r')

work=$(mktemp -d "${TMPDIR:-/tmp}/bitbux-whitespace.XXXXXX")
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

LC_ALL=C
export LC_ALL

: >"$work/report"

# Line-based findings. /dev/null makes grep print the file name even for
# a single file; only "file:line" is kept from each match.
if [ -s "$work/all" ]; then
    xargs grep -n "${CR}\$" /dev/null <"$work/all" 2>/dev/null \
        | cut -d: -f1,2 | sed 's/$/: carriage return at the end of the line/' >>"$work/report" || true
    xargs grep -n "[ ${TAB}]\$" /dev/null <"$work/all" 2>/dev/null \
        | cut -d: -f1,2 | sed 's/$/: trailing whitespace/' >>"$work/report" || true
fi

# The last byte of a non-empty file must be a newline. Command
# substitution drops a trailing newline, so anything left is another byte.
while IFS= read -r file; do
    if [ -s "$file" ] && [ -n "$(tail -c 1 "$file")" ]; then
        printf '%s: no newline at the end of the file\n' "$file" >>"$work/report"
    fi
done <"$work/all"

total=$(wc -l <"$work/all")
findings=$(wc -l <"$work/report")
if [ "$findings" -gt 0 ]; then
    cat "$work/report"
    echo "check-whitespace: $((findings)) finding(s) in $((total)) files" >&2
    exit 1
fi
echo "check-whitespace: $((total)) files clean"
# rework shutdown sequence during reindex
