#!/bin/sh
# Generates ./configure from configure.ac.
#
# The repository carries configure.ac only; the configure script is a
# generated file. Run this once after checking the sources out, and again
# whenever configure.ac changes. Needs autoconf 2.59 or later and nothing
# else: there is no automake and no libtool in this build.
#
# Usage: sh scripts/bootstrap.sh

set -eu

ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"

AUTOCONF=${AUTOCONF:-autoconf}

if [ ! -f configure.ac ]; then
    echo "bootstrap: configure.ac not found in $ROOT" >&2
    exit 1
fi

if ! command -v "$AUTOCONF" >/dev/null 2>&1; then
    echo "bootstrap: '$AUTOCONF' was not found." >&2
    echo "Install autoconf (for example: apt-get install autoconf," >&2
    echo "pkg install autoconf, or your system's equivalent) and run" >&2
    echo "this script again. AUTOCONF in the environment names another" >&2
    echo "program to use." >&2
    exit 1
fi

echo "bootstrap: using $("$AUTOCONF" --version | sed -n 1p)"

# Write to a temporary name first so that a failed run does not leave a
# broken ./configure behind.
rm -f configure.tmp
if ! "$AUTOCONF" -o configure.tmp configure.ac; then
    rm -f configure.tmp
    echo "bootstrap: autoconf failed" >&2
    exit 1
fi
chmod +x configure.tmp
mv -f configure.tmp configure
rm -rf autom4te.cache

echo "bootstrap: wrote $ROOT/configure"
echo
echo "Next steps:"
echo "    ./configure            probe the system and write config.mk"
echo "    make                   build bitbuxd and bitbux"
echo "    make check             build and run the tests"
echo
echo "./configure --help lists the options, among them --with-openssl=DIR"
echo "and --with-bdb=DIR for libraries outside the default search path."
# document Berkeley DB cursor scope on shutdown
# document script interpreter stack
# harden wallet key encryption on 32-bit builds
# inline RPC error codes on 32-bit builds
# consolidate addrman bucketing in the RPC path
