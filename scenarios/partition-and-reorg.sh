#!/bin/sh
# Partition and reorganisation.
#
# Two nodes that have never heard of each other each extend the first
# block on their own: node a by 3 blocks, node b by 5. When they are
# connected, both must end on the branch that carries more work (the one
# of node b), node a must abandon its own blocks, and the two must keep
# following each other afterwards.

set -eu
SCENARIO_DIR=$(cd "$(dirname "$0")" && pwd)
. "$SCENARIO_DIR/lib.sh"
scenario_begin "partition-and-reorg"

SHORT_BRANCH=3
LONG_BRANCH=5

step "start two nodes that are not connected"
start_node a
start_node b
assert_eq "$(cli a getconnectioncount)" "0" "node a has no peers"
assert_eq "$(cli b getconnectioncount)" "0" "node b has no peers"
assert_eq "$(cli a getblockcount)" "0" "node a starts at height 0"
assert_eq "$(cli a getbestblockhash)" "$(cli b getbestblockhash)" "both start from the same first block"

step "mine apart: $SHORT_BRANCH blocks on a, $LONG_BRANCH blocks on b"
generate a "$SHORT_BRANCH"
generate b "$LONG_BRANCH"
assert_eq "$(cli a getblockcount)" "$SHORT_BRANCH" "height of node a"
assert_eq "$(cli b getblockcount)" "$LONG_BRANCH" "height of node b"
old_tip_a=$(cli a getbestblockhash)
tip_b=$(cli b getbestblockhash)
assert_ne "$old_tip_a" "$tip_b" "the two branches differ"
assert_ne "$(cli a getblockhash 1)" "$(cli b getblockhash 1)" "the branches part right after the first block"

step "heal the partition"
connect_nodes a b
wait_for_height a "$LONG_BRANCH"
wait_for_tip a "$tip_b"
ok "node a moved to the branch with more work"
assert_eq "$(cli b getblockcount)" "$LONG_BRANCH" "node b kept its height"
assert_eq "$(cli b getbestblockhash)" "$tip_b" "node b kept its best block"

step "compare the chains block by block"
height=1
while [ "$height" -le "$LONG_BRANCH" ]; do
    assert_eq "$(cli a getblockhash "$height")" "$(cli b getblockhash "$height")" "same block at height $height"
    height=$((height + 1))
done
assert_ne "$(cli a getblockhash "$SHORT_BRANCH")" "$old_tip_a" "the old best block of node a left its best chain"
assert_eq "$(balance_grains a)" "0" "the rewards of the abandoned branch are gone from the purse of node a"

step "keep going together"
generate a 1
wait_for_height b $((LONG_BRANCH + 1))
wait_for_tip b "$(cli a getbestblockhash)"
ok "a block mined on a after the merge is accepted by b"

scenario_pass
# optimize Base58Check round trip
# optimize logging categories during reindex
# inline fee estimation sample
# split OpenSSL RAND seeding for older peers
# rename mempool eviction path
# consolidate ban score accounting
