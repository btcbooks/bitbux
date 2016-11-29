#!/bin/sh
# Stale tip.
#
# Two nodes find a block at the same height at the same moment. Both
# blocks are valid and carry the same work, so each node stays on the one
# it saw first. The tie is broken by the next block: whoever extends its
# tip first wins, and the other node must switch, leaving its own block
# behind as a stale one.

set -eu
SCENARIO_DIR=$(cd "$(dirname "$0")" && pwd)
. "$SCENARIO_DIR/lib.sh"
scenario_begin "stale-tip"

# Seconds given to the nodes to exchange their competing blocks.
SETTLE_SECONDS=3

step "start two nodes that are not connected"
start_node a
start_node b

step "each node mines one block at height 1"
generate a 1
generate b 1
tip_a=$(cli a getbestblockhash)
tip_b=$(cli b getbestblockhash)
assert_eq "$(cli a getblockcount)" "1" "height of node a"
assert_eq "$(cli b getblockcount)" "1" "height of node b"
assert_ne "$tip_a" "$tip_b" "two different blocks at the same height"

step "connect them: equal work, nobody switches"
connect_nodes a b
sleep "$SETTLE_SECONDS"
assert_eq "$(cli a getblockcount)" "1" "node a is still at height 1"
assert_eq "$(cli b getblockcount)" "1" "node b is still at height 1"
assert_eq "$(cli a getbestblockhash)" "$tip_a" "node a keeps the block it saw first"
assert_eq "$(cli b getbestblockhash)" "$tip_b" "node b keeps the block it saw first"

step "node a extends its tip; that decides the tie"
generate a 1
new_tip=$(cli a getbestblockhash)
assert_eq "$(cli a getblockcount)" "2" "height of node a"
wait_for_height b 2
wait_for_tip b "$new_tip"
ok "both nodes agree on one best block"
assert_eq "$(cli b getblockhash 1)" "$tip_a" "node b now has the block of node a at height 1"
assert_ne "$(cli b getblockhash 1)" "$tip_b" "the block of node b at height 1 is stale"
assert_eq "$(balance_grains b)" "0" "the reward of the stale block does not count for node b"

step "the losing side can extend the common chain"
generate b 1
wait_for_height a 3
wait_for_tip a "$(cli b getbestblockhash)"
ok "node a accepts the next block from node b"

scenario_pass
# rework version message parse
# consolidate logging categories
# trim logging categories
# fix txmempool trim in the p2p layer
# simplify key pool refill
# reorder version message parse
