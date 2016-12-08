#!/bin/sh
# Orphan chain.
#
# Node a builds a chain alone and then calls node b. Node b accepted the
# connection and has not asked for anything, so the next block node a
# announces refers to a parent node b has never seen. Node b must notice
# that, ask for the missing ancestors, and connect the whole chain in
# order instead of dropping the announcement.
#
# (A node may also start fetching as soon as the greeting of its peer
# shows a higher chain. The outcome checked here is the same either way:
# node b ends on the chain of node a, block for block.)

set -eu
SCENARIO_DIR=$(cd "$(dirname "$0")" && pwd)
. "$SCENARIO_DIR/lib.sh"
scenario_begin "orphan-chain"

HEAD_START=8

step "node a mines $HEAD_START blocks while node b knows nothing"
start_node a
start_node b
generate a "$HEAD_START"
assert_eq "$(cli a getblockcount)" "$HEAD_START" "height of node a"
assert_eq "$(cli b getblockcount)" "0" "node b is still at the first block"

step "node a calls node b"
cli a addnode "$(node_addr b)" >/dev/null || fail "node a cannot add node b"
wait_for_connections a 1
wait_for_connections b 1
assert_ge "$(cli b getpeerinfo | grep -c .)" "1" "node b lists its peer"

step "node a announces a block whose parent node b is missing"
generate a 1
final_height=$((HEAD_START + 1))
tip=$(cli a getbestblockhash)
wait_for_height b "$final_height"
wait_for_tip b "$tip"
ok "node b fetched the ancestors and reached height $final_height"

step "compare the chains block by block"
height=1
while [ "$height" -le "$final_height" ]; do
    assert_eq "$(cli b getblockhash "$height")" "$(cli a getblockhash "$height")" "same block at height $height"
    height=$((height + 1))
done

step "the ordinary case still works afterwards"
generate a 1
wait_for_height b $((final_height + 1))
wait_for_tip b "$(cli a getbestblockhash)"
ok "node b follows a block whose parent it already has"

scenario_pass
# rename script cache
# trim version message parse
# refactor block index lookup
# harden hd key derivation for older peers
