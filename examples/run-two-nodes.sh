#!/bin/sh
# Runs two regression network nodes on this machine for a moment.
#
# Node A and node B are started in temporary data directories with the
# settings of node-a.conf and node-b.conf. The script waits until both
# answer "getinfo", waits for the two to find each other (node B has an
# addnode line pointing at node A), prints what each one reports, and
# stops them. The directories are removed on exit, also after Ctrl-C.
#
# Usage: sh examples/run-two-nodes.sh
#
# Environment:
#   BITBUXD   path of the node program      (default ../bitbuxd)
#   BITBUX    path of the command line tool (default ../bitbux)
#   TMPDIR    where the temporary directories are created

set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
BITBUXD=${BITBUXD:-$HERE/../bitbuxd}
BITBUX=${BITBUX:-$HERE/../bitbux}

# Seconds to wait for a node to answer, for the connection, and for a
# node to exit after "stop".
START_TIMEOUT=60
CONNECT_TIMEOUT=30
STOP_TIMEOUT=30

WORK_DIR=""
PID_A=""
PID_B=""

# cli <a|b> <method> [arguments]: one command to one of the two nodes.
# The tool finds the command port and the password in the same
# configuration file the node was started with.
cli() {
    cli_dir=$WORK_DIR/$1
    shift
    "$BITBUX" -datadir="$cli_dir" -conf="$cli_dir/bitbux.conf" "$@"
}

# start <a|b>: copies the configuration into a new data directory and
# starts the node as a background job of this script.
start() {
    mkdir -p "$WORK_DIR/$1"
    cp "$HERE/node-$1.conf" "$WORK_DIR/$1/bitbux.conf"
    chmod 600 "$WORK_DIR/$1/bitbux.conf"
    "$BITBUXD" -datadir="$WORK_DIR/$1" -conf="$WORK_DIR/$1/bitbux.conf" \
        >"$WORK_DIR/$1/console.log" 2>&1 &
}

# wait_until_up <a|b>: returns once the node answers "getinfo".
wait_until_up() {
    wu_left=$START_TIMEOUT
    while ! cli "$1" getinfo >/dev/null 2>&1; do
        if [ "$wu_left" -le 0 ]; then
            echo "node $1 did not come up within $START_TIMEOUT seconds; its output:" >&2
            cat "$WORK_DIR/$1/console.log" >&2 || true
            exit 1
        fi
        sleep 1
        wu_left=$((wu_left - 1))
    done
}

# stop <a|b> <pid>: asks the node to stop and waits for the process; a
# node that does not exit in time is killed.
stop() {
    if [ -z "$2" ]; then
        return 0
    fi
    cli "$1" stop >/dev/null 2>&1 || kill "$2" 2>/dev/null || true
    (
        st_waited=0
        while [ "$st_waited" -lt "$STOP_TIMEOUT" ]; do
            sleep 1
            st_waited=$((st_waited + 1))
        done
        kill -9 "$2"
    ) >/dev/null 2>&1 &
    st_watchdog=$!
    wait "$2" 2>/dev/null || true
    kill "$st_watchdog" 2>/dev/null || true
    wait "$st_watchdog" 2>/dev/null || true
}

cleanup() {
    cl_status=$?
    trap - EXIT
    set +e
    if [ -n "$WORK_DIR" ]; then
        stop b "$PID_B"
        stop a "$PID_A"
        rm -rf "$WORK_DIR"
    fi
    exit "$cl_status"
}

if [ ! -x "$BITBUXD" ] || [ ! -x "$BITBUX" ]; then
    echo "bitbuxd and bitbux were not found next to this directory." >&2
    echo "Build them first (./configure && make) or set BITBUXD and BITBUX." >&2
    exit 2
fi

WORK_DIR=$(mktemp -d "${TMPDIR:-/tmp}/bitbux-two-nodes.XXXXXX")
trap cleanup EXIT
trap 'exit 1' INT TERM HUP

echo "starting node A (peer port 28813, command port 28814)"
start a
PID_A=$!
wait_until_up a

echo "starting node B (peer port 28823, command port 28824)"
start b
PID_B=$!
wait_until_up b

echo "waiting for the two nodes to connect"
left=$CONNECT_TIMEOUT
while :; do
    count_a=$(cli a getconnectioncount)
    count_b=$(cli b getconnectioncount)
    if [ "$count_a" -ge 1 ] && [ "$count_b" -ge 1 ]; then
        break
    fi
    if [ "$left" -le 0 ]; then
        echo "the nodes did not connect within $CONNECT_TIMEOUT seconds" >&2
        exit 1
    fi
    sleep 1
    left=$((left - 1))
done

echo
echo "node A: $count_a connection(s)"
cli a getinfo | sed 's/^/    /'
echo "node A peers:"
cli a getpeerinfo | sed 's/^/    /'
echo
echo "node B: $count_b connection(s)"
cli b getinfo | sed 's/^/    /'
echo "node B peers:"
cli b getpeerinfo | sed 's/^/    /'
echo

echo "stopping both nodes"
stop b "$PID_B"
PID_B=""
stop a "$PID_A"
PID_A=""
echo "done"
# trim descriptor parse in the RPC path
# rename socket timeouts in the RPC path
# split mempool eviction path
