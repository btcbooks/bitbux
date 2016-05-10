#!/bin/sh
# Creates the source archive bitbux-<version>.tar.gz.
#
# The version comes from AC_INIT in configure.ac. The archive unpacks
# into one directory, bitbux-<version>/, holding the sources.
#
# Which files go in:
#   - when the top directory is the root of a git work tree: the files
#     git tracks there;
#   - otherwise: every file below the top directory except build output
#     (objects, the built programs, test and benchmark programs, files
#     written by ./configure, release and coverage directories, earlier
#     archives, editor backups).
# In both cases a generated ./configure is added when it exists, so that
# the archive builds on a machine without autoconf.
#
# Usage: sh scripts/package-tar.sh [output file]
#
# The default output file is bitbux-<version>.tar.gz in the top
# directory.

set -eu

ROOT=$(cd "$(dirname "$0")/.." && pwd -P)
cd "$ROOT"

if [ "$#" -gt 1 ]; then
    echo "usage: sh scripts/package-tar.sh [output file]" >&2
    exit 2
fi

VERSION=$(sed -n 's/^AC_INIT(\[bitbux\], *\[\([^]]*\)\]).*/\1/p' configure.ac)
if [ -z "$VERSION" ]; then
    echo "package-tar: cannot read the version from configure.ac" >&2
    exit 1
fi
NAME=bitbux-$VERSION
OUTPUT=${1:-$ROOT/$NAME.tar.gz}
# An output path relative to where the script was called from would be
# misread after the change of directory above.
case $OUTPUT in
    /*) ;;
    *) echo "package-tar: give the output file as an absolute path" >&2; exit 2 ;;
esac

work=$(mktemp -d "${TMPDIR:-/tmp}/bitbux-package.XXXXXX")
trap 'rm -rf "$work"' EXIT
trap 'exit 2' INT TERM HUP

# list_tracked: prints the tracked files; fails when this directory is
# not the root of a git work tree or nothing is tracked in it.
list_tracked() {
    command -v git >/dev/null 2>&1 || return 1
    lt_top=$(git rev-parse --show-toplevel 2>/dev/null) || return 1
    lt_top=$(cd "$lt_top" && pwd -P)
    [ "$lt_top" = "$ROOT" ] || return 1
    git ls-files >"$work/tracked"
    [ -s "$work/tracked" ] || return 1
    cat "$work/tracked"
}

# list_tree: prints every file that is not build output.
list_tree() {
    find . -type f | sed 's|^\./||' | while IFS= read -r file; do
        case $file in
            .git/*|build/*|release/*|coverage/*|autom4te.cache/*) continue ;;
            bitbuxd|bitbux|tests/run_all) continue ;;
            configure|config.mk|config.log|config.status) continue ;;
            bitbux-*.tar.gz) continue ;;
            *.o|*.d|*.a|*.gcda|*.gcno|*.gcov|*~|*.swp|.#*|*/.#*) continue ;;
            benches/bench_*.cpp) ;;
            benches/bench_*) continue ;;
            analysis/fuzz/*_fuzz) continue ;;
        esac
        printf '%s\n' "$file"
    done
}

if list_tracked >"$work/files"; then
    echo "package-tar: packaging the files tracked by git"
else
    echo "package-tar: no git work tree here, packaging the tree without build output"
    list_tree >"$work/files"
fi
if [ -f configure ] && ! grep -F -x configure "$work/files" >/dev/null; then
    echo configure >>"$work/files"
fi
sort "$work/files" >"$work/sorted"

count=$(wc -l <"$work/sorted")
if [ "$count" -eq 0 ]; then
    echo "package-tar: no files to package" >&2
    exit 1
fi

# Copy the files into a staging directory named like the archive root.
stage=$work/$NAME
mkdir -p "$stage"
while IFS= read -r file; do
    if [ ! -f "$file" ]; then
        echo "package-tar: listed file is missing: $file" >&2
        exit 1
    fi
    mkdir -p "$stage/$(dirname "$file")"
    cp -p "$file" "$stage/$file"
done <"$work/sorted"

(cd "$work" && tar -cf - "$NAME") | gzip -9 >"$work/archive.tar.gz"
mv -f "$work/archive.tar.gz" "$OUTPUT"

echo "package-tar: wrote $OUTPUT ($((count)) files)"
# inline script cache in the RPC path
