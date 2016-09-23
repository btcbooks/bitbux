#!/bin/sh
# Installs an operator-provided seed list into a data directory.
#
# A new node needs the address of at least one other node. Bitbux does
# not look such addresses up anywhere: no name service, no web page, no
# third party is contacted, neither by the node nor by this script. The
# operator supplies the list, and this script only checks it and puts it
# where the node reads it at start (seeds.txt in the data directory).
#
# Usage: sh scripts/fetch-seeds.sh [-d datadir] [-n main|regnet] [-o file] [list]
#
#   list         file with one "host" or "host:port" per line; "-" or no
#                argument reads standard input
#   -d datadir   data directory (default: $HOME/.bitbux)
#   -n network   main (default) or regnet; selects the default port and,
#                for regnet, the "regnet" directory below the data
#                directory
#   -o file      write to this file instead of <datadir>/seeds.txt;
#                "-" writes to standard output
#
# Input rules: "#" starts a comment, blank lines are skipped, a host is a
# dotted IPv4 address or a host name, a port is 1 to 65535. Every entry
# is written as "host:port" with host names in lower case, the default
# port of the network filled in, and duplicates removed. If any line is
# not understood, the problems are listed and nothing is written.
#
# Exit status: 0 written, 1 invalid input, 2 usage or file problem.

set -eu

MAIN_PORT=7813
REGNET_PORT=17813
MAX_PORT=65535
MAX_HOST_LENGTH=253
MAX_LABEL_LENGTH=63
MAX_OCTET=255
SEEDS_NAME=seeds.txt

usage() {
    echo "usage: sh scripts/fetch-seeds.sh [-d datadir] [-n main|regnet] [-o file] [list]" >&2
    exit 2
}

datadir=${HOME:-.}/.bitbux
network=main
output=""

while getopts "d:n:o:h" option; do
    case $option in
        d) datadir=$OPTARG ;;
        n) network=$OPTARG ;;
        o) output=$OPTARG ;;
        *) usage ;;
    esac
done
shift $((OPTIND - 1))
if [ "$#" -gt 1 ]; then
    usage
fi
input=${1:--}

case $network in
    main) default_port=$MAIN_PORT; target_dir=$datadir ;;
    regnet) default_port=$REGNET_PORT; target_dir=$datadir/regnet ;;
    *) echo "fetch-seeds: unknown network '$network' (main or regnet)" >&2; exit 2 ;;
esac
if [ -z "$output" ]; then
    output=$target_dir/$SEEDS_NAME
fi

if [ "$input" != "-" ] && [ ! -r "$input" ]; then
    echo "fetch-seeds: cannot read $input" >&2
    exit 2
fi

# is_number <text>: decimal digits only, no leading zero except "0".
is_number() {
    case $1 in
        ''|*[!0-9]*) return 1 ;;
        0) return 0 ;;
        0*) return 1 ;;
    esac
    return 0
}

valid_port() {
    is_number "$1" || return 1
    [ "${#1}" -le 5 ] || return 1
    [ "$1" -ge 1 ] && [ "$1" -le "$MAX_PORT" ]
}

# valid_ipv4 <text>: four numbers from 0 to 255 separated by dots.
valid_ipv4() {
    case $1 in
        *.*.*.*.*) return 1 ;;
        *.*.*.*) ;;
        *) return 1 ;;
    esac
    vi_rest=$1
    vi_count=0
    while [ "$vi_count" -lt 4 ]; do
        vi_part=${vi_rest%%.*}
        is_number "$vi_part" || return 1
        [ "${#vi_part}" -le 3 ] || return 1
        [ "$vi_part" -le "$MAX_OCTET" ] || return 1
        vi_rest=${vi_rest#*.}
        vi_count=$((vi_count + 1))
    done
    return 0
}

# valid_hostname <text>: labels of letters, digits and hyphens separated
# by dots; no label is empty, too long, or starts or ends with a hyphen.
valid_hostname() {
    [ "${#1}" -le "$MAX_HOST_LENGTH" ] || return 1
    case $1 in
        ''|*[!A-Za-z0-9.-]*) return 1 ;;
        .*|*.|*..*) return 1 ;;
        -*|*-|*.-*|*-.*) return 1 ;;
    esac
    vh_rest=$1.
    while [ -n "$vh_rest" ]; do
        vh_label=${vh_rest%%.*}
        [ "${#vh_label}" -le "$MAX_LABEL_LENGTH" ] || return 1
        vh_rest=${vh_rest#*.}
    done
    return 0
}

valid_host() {
    case $1 in
        *[!0-9.]*) valid_hostname "$1" ;;
        *) valid_ipv4 "$1" ;;
    esac
}

work=$(mktemp -d "${TMPDIR:-/tmp}/bitbux-seeds.XXXXXX")
trap 'rm -rf "$work"' EXIT
trap 'exit 2' INT TERM HUP
: >"$work/entries"

if [ "$input" = "-" ]; then
    cat >"$work/input"
else
    cat "$input" >"$work/input"
fi

line_number=0
problems=0
entries=0
duplicates=0
# The last line may lack its newline; read still fills the variable.
while IFS= read -r line || [ -n "$line" ]; do
    line_number=$((line_number + 1))
    # Drop the comment, a carriage return and the surrounding blanks.
    entry=$(printf '%s\n' "$line" | tr -d '\r' | sed -e 's/#.*$//' -e 's/^[[:space:]]*//' -e 's/[[:space:]]*$//')
    if [ -z "$entry" ]; then
        continue
    fi
    case $entry in
        *[[:space:]]*)
            echo "fetch-seeds: line $line_number: more than one entry on the line: $entry" >&2
            problems=$((problems + 1))
            continue
            ;;
    esac
    case $entry in
        *:*:*)
            echo "fetch-seeds: line $line_number: more than one ':' (only IPv4 and host names are supported): $entry" >&2
            problems=$((problems + 1))
            continue
            ;;
        *:*)
            host=${entry%:*}
            port=${entry#*:}
            ;;
        *)
            host=$entry
            port=$default_port
            ;;
    esac
    if ! valid_port "$port"; then
        echo "fetch-seeds: line $line_number: bad port '$port': $entry" >&2
        problems=$((problems + 1))
        continue
    fi
    if ! valid_host "$host"; then
        echo "fetch-seeds: line $line_number: bad host '$host': $entry" >&2
        problems=$((problems + 1))
        continue
    fi
    host=$(printf '%s' "$host" | tr 'A-Z' 'a-z')
    if grep -F -x "$host:$port" "$work/entries" >/dev/null; then
        duplicates=$((duplicates + 1))
        continue
    fi
    printf '%s\n' "$host:$port" >>"$work/entries"
    entries=$((entries + 1))
done <"$work/input"

if [ "$problems" -gt 0 ]; then
    echo "fetch-seeds: $problems line(s) not understood, nothing written" >&2
    exit 1
fi

{
    echo "# Bitbux seed list for the $network network."
    echo "# Written by scripts/fetch-seeds.sh from a list supplied by the operator."
    echo "# One host:port per line; \"#\" starts a comment."
    cat "$work/entries"
} >"$work/output"

if [ "$output" = "-" ]; then
    cat "$work/output"
else
    output_dir=$(dirname "$output")
    if ! mkdir -p "$output_dir"; then
        echo "fetch-seeds: cannot create $output_dir" >&2
        exit 2
    fi
    # Write next to the target and rename, so that a node starting at
    # the same moment never reads half a file.
    if ! cp "$work/output" "$output.new" || ! mv -f "$output.new" "$output"; then
        rm -f "$output.new"
        echo "fetch-seeds: cannot write $output" >&2
        exit 2
    fi
    echo "fetch-seeds: wrote $entries entr$([ "$entries" -eq 1 ] && echo y || echo ies) to $output ($duplicates duplicate(s) dropped)" >&2
fi
if [ "$entries" -eq 0 ]; then
    echo "fetch-seeds: the list is empty; the node will rely on addnode and connect" >&2
fi
# guard datadir path build
# rename Berkeley DB cursor scope in the p2p layer
# optimize bloom filter sizing
