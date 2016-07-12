#!/bin/sh
# Shared helpers of the Bitbux scenarios.
#
# This file is sourced, not run. A scenario starts like this:
#
#     set -eu
#     SCENARIO_DIR=$(cd "$(dirname "$0")" && pwd)
#     . "$SCENARIO_DIR/lib.sh"
#     scenario_begin "name of the scenario"
#
# and ends with "scenario_pass". Everything in between drives regression
# network nodes through the "bitbux" command line tool.
#
# Environment:
#   BITBUXD           path of the node program     (default ../bitbuxd)
#   BITBUX            path of the command line tool (default ../bitbux)
#   BITBUX_PORT_BASE  first local TCP port to use   (default 29000)
#   BITBUX_TIMEOUT    seconds to wait for an expected state (default 60)
#   BITBUX_KEEP       set to 1 to keep the data directories afterwards
#   TMPDIR            where the temporary directory is created
#
# Nodes are named with letters and digits ("a", "b", "c2"). Each node gets
# a data directory under the temporary directory and two ports: the
# peer-to-peer port BITBUX_PORT_BASE + 10 * n and the command port one
# above it, where n counts the nodes from 0 in the order of first use.

set -eu

if [ -z "${SCENARIO_DIR:-}" ]; then
    echo "lib.sh: SCENARIO_DIR must be set before sourcing" >&2
    exit 2
fi

BITBUXD=${BITBUXD:-$SCENARIO_DIR/../bitbuxd}
BITBUX=${BITBUX:-$SCENARIO_DIR/../bitbux}
BITBUX_PORT_BASE=${BITBUX_PORT_BASE:-29000}
BITBUX_TIMEOUT=${BITBUX_TIMEOUT:-60}
BITBUX_KEEP=${BITBUX_KEEP:-0}

# Seconds a node gets to exit after "stop" before it is killed.
STOP_TIMEOUT=30
# Offset of a port inside the range of the scenario on which nothing ever
# listens; an isolated node is pointed at it so that it finds nobody.
ISOLATION_PORT_OFFSET=9
# Ports reserved per node.
PORTS_PER_NODE=10
# Grains in one bux.
COIN=100000000

SCENARIO_NAME="scenario"
WORK_DIR=""
NODE_NAMES=""
NODE_COUNT=0
# A value that only guards the command ports of the throwaway nodes of
# this run.
RPC_PASSWORD="scenario-local-$$"

# ----------------------------------------------------------------------
# Reporting
# ----------------------------------------------------------------------

step() {
    echo "--- $*"
}

ok() {
    echo "ok: $*"
}

# Prints the end of the console output and of the journal of every node.
dump_logs() {
    for dl_name in $NODE_NAMES; do
        eval "dl_dir=\$NODE_${dl_name}_DIR"
        for dl_file in "$dl_dir/console.log" "$dl_dir/regnet/journal.log" "$dl_dir/journal.log"; do
            if [ -s "$dl_file" ]; then
                echo "----- node $dl_name: last lines of $dl_file" >&2
                tail -n 30 "$dl_file" >&2 || true
            fi
        done
    done
}

# Reports a failed expectation and ends the scenario with status 1. The
# exit trap stops the nodes.
fail() {
    echo "FAIL: $SCENARIO_NAME: $*" >&2
    dump_logs
    exit 1
}

# assert_eq <actual> <expected> <what is being checked>
assert_eq() {
    if [ "$1" = "$2" ]; then
        ok "$3"
    else
        fail "$3: expected '$2', got '$1'"
    fi
}

# assert_ne <actual> <unexpected> <what is being checked>
assert_ne() {
    if [ "$1" != "$2" ]; then
        ok "$3"
    else
        fail "$3: both are '$1'"
    fi
}

# assert_ge <actual> <minimum> <what is being checked>, on integers.
assert_ge() {
    if [ "$1" -ge "$2" ]; then
        ok "$3"
    else
        fail "$3: expected at least $2, got $1"
    fi
}

scenario_pass() {
    echo "PASS: $SCENARIO_NAME"
}

# ----------------------------------------------------------------------
# Set-up and tear-down
# ----------------------------------------------------------------------

# Stops every node and removes the temporary directory. Runs from the
# exit trap, so it must not fail and must keep the exit status.
cleanup() {
    cl_status=$?
    trap - EXIT
    set +e
    for cl_name in $NODE_NAMES; do
        stop_node "$cl_name"
    done
    if [ -n "$WORK_DIR" ] && [ -d "$WORK_DIR" ]; then
        if [ "$BITBUX_KEEP" = "1" ]; then
            echo "data directories kept in $WORK_DIR"
        else
            rm -rf "$WORK_DIR"
        fi
    fi
    exit "$cl_status"
}

# scenario_begin <name>: checks the programs, creates the temporary
# directory and installs the traps.
scenario_begin() {
    SCENARIO_NAME=$1
    if [ ! -x "$BITBUXD" ]; then
        echo "FAIL: $SCENARIO_NAME: node program not found at $BITBUXD (build it or set BITBUXD)" >&2
        exit 2
    fi
    if [ ! -x "$BITBUX" ]; then
        echo "FAIL: $SCENARIO_NAME: command line tool not found at $BITBUX (build it or set BITBUX)" >&2
        exit 2
    fi
    WORK_DIR=$(mktemp -d "${TMPDIR:-/tmp}/bitbux-scenario.XXXXXX")
    trap cleanup EXIT
    trap 'exit 1' INT TERM HUP
    echo "=== $SCENARIO_NAME"
}

# ----------------------------------------------------------------------
# Nodes
# ----------------------------------------------------------------------

# prepare_node <name>: assigns the data directory and the ports of a node
# on first use. Safe to call again.
prepare_node() {
    eval "pn_known=\${NODE_${1}_DIR:-}"
    if [ -n "$pn_known" ]; then
        return 0
    fi
    pn_port=$((BITBUX_PORT_BASE + PORTS_PER_NODE * NODE_COUNT))
    eval "NODE_${1}_DIR=\$WORK_DIR/node-$1"
    eval "NODE_${1}_PORT=$pn_port"
    eval "NODE_${1}_RPCPORT=$((pn_port + 1))"
    eval "NODE_${1}_PID="
    mkdir -p "$WORK_DIR/node-$1"
    NODE_NAMES="$NODE_NAMES $1"
    NODE_COUNT=$((NODE_COUNT + 1))
}

# require_node <name>: ends the scenario when the node was never prepared.
# The three functions below are meant for command substitution, where a
# node could not be registered for the rest of the script.
require_node() {
    eval "rn_known=\${NODE_${1}_DIR:-}"
    if [ -z "$rn_known" ]; then
        echo "FAIL: $SCENARIO_NAME: node $1 is used before prepare_node or start_node" >&2
        exit 1
    fi
}

# node_dir <name>: data directory given to the node with -datadir.
node_dir() {
    require_node "$1"
    eval "echo \$NODE_${1}_DIR"
}

# node_net_dir <name>: directory in which a regression network node keeps
# its purse, journal and ledger.
node_net_dir() {
    require_node "$1"
    eval "echo \$NODE_${1}_DIR/regnet"
}

# node_addr <name>: "host:port" of the peer-to-peer side of a node.
node_addr() {
    require_node "$1"
    eval "echo 127.0.0.1:\$NODE_${1}_PORT"
}

# launch_node <name> <listen> [extra node options]
launch_node() {
    ln_name=$1
    ln_listen=$2
    shift 2
    prepare_node "$ln_name"
    eval "ln_dir=\$NODE_${ln_name}_DIR; ln_port=\$NODE_${ln_name}_PORT"
    eval "ln_rpcport=\$NODE_${ln_name}_RPCPORT; ln_pid=\$NODE_${ln_name}_PID"
    if [ -n "$ln_pid" ]; then
        fail "node $ln_name is already running"
    fi
    "$BITBUXD" -datadir="$ln_dir" -regnet \
        -port="$ln_port" -bind=127.0.0.1 -listen="$ln_listen" \
        -rpcport="$ln_rpcport" -rpcbind=127.0.0.1 -rpcpassword="$RPC_PASSWORD" \
        "$@" >>"$ln_dir/console.log" 2>&1 &
    eval "NODE_${ln_name}_PID=$!"
    wait_for_rpc "$ln_name"
}

# start_node <name> [extra node options]: starts a listening node, for
# example "start_node b -addnode=$(node_addr a)", and returns once it
# answers commands. A stopped node keeps its data directory, so calling
# this again restarts it.
start_node() {
    sn_name=$1
    shift
    launch_node "$sn_name" 1 "$@"
}

# start_node_isolated <name>: starts a node that neither accepts
# connections nor finds anybody to connect to, whatever its address table
# says. Used to cut a node off from the others without losing its data.
start_node_isolated() {
    launch_node "$1" 0 "-connect=127.0.0.1:$((BITBUX_PORT_BASE + ISOLATION_PORT_OFFSET))"
}

# stop_node <name>: asks the node to stop and waits for the process. A
# node that does not exit in time is killed. Does nothing for a node that
# is not running.
stop_node() {
    eval "st_pid=\${NODE_${1}_PID:-}"
    if [ -z "$st_pid" ]; then
        return 0
    fi
    cli "$1" stop >/dev/null 2>&1 || kill "$st_pid" 2>/dev/null || true
    # The watchdog ends a node that ignores the request; it is cancelled
    # as soon as the node is gone.
    (
        st_waited=0
        while [ "$st_waited" -lt "$STOP_TIMEOUT" ]; do
            sleep 1
            st_waited=$((st_waited + 1))
        done
        kill -9 "$st_pid"
    ) >/dev/null 2>&1 &
    st_watchdog=$!
    wait "$st_pid" 2>/dev/null || true
    kill "$st_watchdog" 2>/dev/null || true
    wait "$st_watchdog" 2>/dev/null || true
    eval "NODE_${1}_PID="
}

# cli <name> <method> [arguments]: sends one command to a node and prints
# the answer lines. The exit status is the one of the tool: 0, 1 when the
# node answered with an error, 2 when it could not be reached.
cli() {
    cli_name=$1
    shift
    eval "cli_dir=\$NODE_${cli_name}_DIR; cli_rpcport=\$NODE_${cli_name}_RPCPORT"
    "$BITBUX" -datadir="$cli_dir" -regnet -rpcport="$cli_rpcport" \
        -rpcpassword="$RPC_PASSWORD" "$@"
}

# ----------------------------------------------------------------------
# Waiting
# ----------------------------------------------------------------------

# wait_for_rpc <name> [seconds]: until the node answers a command.
wait_for_rpc() {
    wr_left=${2:-$BITBUX_TIMEOUT}
    while ! cli "$1" getblockcount >/dev/null 2>&1; do
        if [ "$wr_left" -le 0 ]; then
            fail "node $1 does not answer commands"
        fi
        sleep 1
        wr_left=$((wr_left - 1))
    done
}

# wait_for_height <name> <height> [seconds]: until the best chain of the
# node has exactly this height.
wait_for_height() {
    wh_left=${3:-$BITBUX_TIMEOUT}
    while :; do
        wh_now=$(cli "$1" getblockcount 2>/dev/null || echo "?")
        if [ "$wh_now" = "$2" ]; then
            return 0
        fi
        if [ "$wh_left" -le 0 ]; then
            fail "node $1 stays at height $wh_now, expected $2"
        fi
        sleep 1
        wh_left=$((wh_left - 1))
    done
}

# wait_for_tip <name> <hash> [seconds]: until the best block of the node
# is the given one.
wait_for_tip() {
    wt_left=${3:-$BITBUX_TIMEOUT}
    while :; do
        wt_now=$(cli "$1" getbestblockhash 2>/dev/null || echo "?")
        if [ "$wt_now" = "$2" ]; then
            return 0
        fi
        if [ "$wt_left" -le 0 ]; then
            fail "node $1 has best block $wt_now, expected $2"
        fi
        sleep 1
        wt_left=$((wt_left - 1))
    done
}

# wait_for_connections <name> <count> [seconds]: until the node has at
# least this many peers; with a count of 0, until it has none.
wait_for_connections() {
    wc_left=${3:-$BITBUX_TIMEOUT}
    while :; do
        wc_now=$(cli "$1" getconnectioncount 2>/dev/null || echo "?")
        case $wc_now in
            ''|*[!0-9]*) ;;
            *)
                if [ "$2" -eq 0 ] && [ "$wc_now" -eq 0 ]; then
                    return 0
                fi
                if [ "$2" -gt 0 ] && [ "$wc_now" -ge "$2" ]; then
                    return 0
                fi
                ;;
        esac
        if [ "$wc_left" -le 0 ]; then
            fail "node $1 has $wc_now connections, expected $2"
        fi
        sleep 1
        wc_left=$((wc_left - 1))
    done
}

# wait_for_pool <name> <txid> [seconds]: until the memory pool of the node
# holds the transaction.
wait_for_pool() {
    wp_left=${3:-$BITBUX_TIMEOUT}
    while ! cli "$1" getpoolinfo 2>/dev/null | grep "$2" >/dev/null; do
        if [ "$wp_left" -le 0 ]; then
            fail "transaction $2 does not reach the memory pool of node $1"
        fi
        sleep 1
        wp_left=$((wp_left - 1))
    done
}

# connect_nodes <a> <b>: connects two running, listening nodes and waits
# until both count a peer. Each side calls the other one, because it is
# the calling side that asks its peer for the blocks it is missing; the
# second call may be refused as a duplicate, which is fine.
connect_nodes() {
    cn_addr_a=$(node_addr "$1")
    cn_addr_b=$(node_addr "$2")
    cli "$1" addnode "$cn_addr_b" >/dev/null || fail "node $1 cannot add node $2"
    cli "$2" addnode "$cn_addr_a" >/dev/null 2>&1 || true
    wait_for_connections "$1" 1
    wait_for_connections "$2" 1
}

# ----------------------------------------------------------------------
# Small conveniences
# ----------------------------------------------------------------------

# generate <name> <count>: mines blocks on a node, discarding the hashes.
generate() {
    cli "$1" generate "$2" >/dev/null || fail "node $1 cannot generate $2 blocks"
}

# to_grains <amount in bux>: decimal text such as "12.5" as an integer
# number of grains.
to_grains() {
    tg_whole=${1%%.*}
    case $1 in
        *.*) tg_frac=${1#*.} ;;
        *) tg_frac="" ;;
    esac
    # Pad the fraction to eight digits, then drop leading zeros so that
    # the shell does not read it as an octal number.
    tg_frac=$(printf '%s00000000' "$tg_frac" | cut -c1-8 | sed 's/^0*//')
    echo $((${tg_whole:-0} * COIN + ${tg_frac:-0}))
}

# from_grains <grains>: the amount as bux with eight decimals.
from_grains() {
    printf '%d.%08d\n' $(($1 / COIN)) $(($1 % COIN))
}

# balance_grains <name>: confirmed balance of the purse of a node.
balance_grains() {
    bg_text=$(cli "$1" getbalance) || fail "node $1 cannot report its balance"
    to_grains "$bg_text"
}

# block_has_tx <name> <height> <txid>: true when the block at the given
# height of the best chain of the node lists the transaction.
block_has_tx() {
    bh_hash=$(cli "$1" getblockhash "$2") || fail "node $1 has no block at height $2"
    cli "$1" getblock "$bh_hash" | grep "^tx=$3\$" >/dev/null
}
# simplify OpenSSL RAND seeding in the RPC path
# optimize datadir path build
