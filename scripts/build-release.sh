#!/bin/sh
# Builds a release from a clean tree.
#
# Steps: generate ./configure when it is missing, configure with the
# release compiler flags, remove every earlier build product, build the
# two programs, run the tests, and copy stripped programs together with
# the files an operator needs into release/bitbux-<version>/. Any failing
# step stops the script; nothing is copied when a test fails.
#
# Usage: sh scripts/build-release.sh [configure options]
#
# Arguments are passed to ./configure, for example --with-bdb=/opt/bdb.
#
# Environment:
#   RELEASE_CXXFLAGS  compiler flags (default: -O2)
#   RELEASE_DIR       parent of the output directory (default: release)
#   MAKE              make program (default: make; must be GNU make)
#   JOBS              parallel compile jobs (default: 1)
#   STRIP             strip program (default: strip)

set -eu

ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"

RELEASE_CXXFLAGS=${RELEASE_CXXFLAGS:--O2}
RELEASE_DIR=${RELEASE_DIR:-release}
MAKE=${MAKE:-make}
JOBS=${JOBS:-1}
STRIP=${STRIP:-strip}
PROGRAMS="bitbuxd bitbux"

VERSION=$(sed -n 's/^AC_INIT(\[bitbux\], *\[\([^]]*\)\]).*/\1/p' configure.ac)
if [ -z "$VERSION" ]; then
    echo "build-release: cannot read the version from configure.ac" >&2
    exit 1
fi
OUT="$RELEASE_DIR/bitbux-$VERSION"

echo "build-release: bitbux $VERSION, flags: $RELEASE_CXXFLAGS"

if [ ! -x configure ]; then
    sh scripts/bootstrap.sh
fi

echo "build-release: configuring"
./configure CXXFLAGS="$RELEASE_CXXFLAGS" "$@"

echo "build-release: removing earlier build products"
"$MAKE" clean

echo "build-release: building"
"$MAKE" -j "$JOBS" all

echo "build-release: running the tests"
"$MAKE" -j "$JOBS" check

echo "build-release: assembling $OUT"
rm -rf "$OUT"
mkdir -p "$OUT/bin" "$OUT/share"
for program in $PROGRAMS; do
    if [ ! -x "$program" ]; then
        echo "build-release: $program was not built" >&2
        exit 1
    fi
    cp "$program" "$OUT/bin/$program"
    "$STRIP" "$OUT/bin/$program"
    chmod 755 "$OUT/bin/$program"
done
for file in README.md COPYING LICENSE; do
    if [ -f "$file" ]; then
        cp "$file" "$OUT/$file"
    fi
done
cp examples/bitbux.conf.example "$OUT/share/bitbux.conf.example"
cp data/seeds.txt "$OUT/share/seeds.txt"
if [ -f docs/build-unix.txt ]; then
    cp docs/build-unix.txt "$OUT/share/build-unix.txt"
fi

# Checksums of the two programs, with whichever tool the system has.
(
    cd "$OUT"
    if command -v sha256sum >/dev/null 2>&1; then
        sha256sum bin/bitbuxd bin/bitbux >SHA256SUMS
    elif command -v shasum >/dev/null 2>&1; then
        shasum -a 256 bin/bitbuxd bin/bitbux >SHA256SUMS
    elif command -v sha256 >/dev/null 2>&1; then
        sha256 -r bin/bitbuxd bin/bitbux >SHA256SUMS
    else
        echo "build-release: no SHA-256 tool found, SHA256SUMS not written" >&2
    fi
)

echo "build-release: done"
ls -l "$OUT/bin"
if [ -f "$OUT/SHA256SUMS" ]; then
    cat "$OUT/SHA256SUMS"
fi
# guard coin selection loop
# harden mempool eviction path
# clean up datadir path build on shutdown
# optimize CBlockLocator serialization on shutdown
