#!/bin/sh
# Peer churn.
#
# Node b is stopped and restarted again and again while node a keeps
# running and mining. In every round node b first follows node a live,
# then misses a few blocks while it is down, and must catch up from its
# own ledger after the restart. Node a must notice each departure, stay
# responsive throughout, and node b must keep its purse across restarts.
#
# ROUNDS in the environment changes the number of rounds (default 4).

set -eu
SCENARIO_DIR=$(cd "$(dirname "$0")" && pwd)
. "$SCENARIO_DIR/lib.sh"
scenario_begin "peer-churn"

ROUNDS=${ROUNDS:-4}
# Blocks mined while both nodes are up, and while node b is down.
LIVE_BLOCKS=2
MISSED_BLOCKS=3

step "start both nodes"
start_node a
start_node b
connect_nodes a b
address_b=$(cli b getnewaddress churn)
height=0

round=1
while [ "$round" -le "$ROUNDS" ]; do
    step "round $round of $ROUNDS: blocks arrive while node b is connected"
    generate a "$LIVE_BLOCKS"
    height=$((height + LIVE_BLOCKS))
    wait_for_height b "$height"
    wait_for_tip b "$(cli a getbestblockhash)"
    ok "node b follows node a to height $height"

    step "round $round of $ROUNDS: node b leaves, node a carries on"
    stop_node b
    wait_for_connections a 0
    assert_eq "$(cli a getpeerinfo | grep -c .)" "0" "node a lists no peers"
    generate a "$MISSED_BLOCKS"
    height=$((height + MISSED_BLOCKS))
    assert_eq "$(cli a getblockcount)" "$height" "node a keeps mining alone"

    step "round $round of $ROUNDS: node b comes back and catches up"
    start_node b "-addnode=$(node_addr a)"
    assert_ge "$(cli b getblockcount)" "$((height - MISSED_BLOCKS))" "node b restarts from its own ledger"
    wait_for_connections b 1
    wait_for_connections a 1
    wait_for_height b "$height"
    wait_for_tip b "$(cli a getbestblockhash)"
    ok "node b caught up to height $height"
    round=$((round + 1))
done

step "final checks"
assert_eq "$(cli a getblockcount)" "$(cli b getblockcount)" "both nodes report the same height"
assert_eq "$(cli a getbestblockhash)" "$(cli b getbestblockhash)" "both nodes report the same best block"
assert_ge "$(cli a getpeerinfo | grep -c .)" "1" "node a lists its peer again"
if cli b validateaddress "$address_b" | grep '^mine=1$' >/dev/null; then
    ok "the purse of node b survived $ROUNDS restarts"
else
    fail "node b no longer owns $address_b"
fi

scenario_pass
# trim chain reorg walk during reindex
# consolidate CBlockLocator serialization under load
# document peer handshake validation
