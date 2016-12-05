#!/bin/sh
# Double spend attempt.
#
# Node a pays node b and sees the payment confirmed in a block of its
# own. Meanwhile node b, cut off from node a, builds a longer branch that
# does not contain the payment. When the two meet again the longer branch
# wins:
#
#   - the block that confirmed the payment is abandoned, so the payment
#     is no longer in the best chain of either node;
#   - the coins it spends stay committed to it: an attempt to spend them
#     a second time is refused by the purse or by the ledger rules;
#   - once a new block is mined, the payment is confirmed again, exactly
#     once, and node b holds exactly the amount paid.

set -eu
SCENARIO_DIR=$(cd "$(dirname "$0")" && pwd)
. "$SCENARIO_DIR/lib.sh"
scenario_begin "double-spend-attempt"

# Common history. Long enough that most of the balance of node a is
# mature, so that the payment below uses far more coins than can mature
# while the scenario runs.
COMMON_BLOCKS=20
# Blocks node b mines alone; one more than node a does.
SECRET_BLOCKS=3
# Left unspent by the payment to cover the fee.
FEE_ROOM=$COIN
# The payment must be larger than everything that can mature later.
MIN_PAYMENT=$((200 * COIN))

step "build a common chain of $COMMON_BLOCKS blocks"
start_node a
start_node b
connect_nodes a b
generate a "$COMMON_BLOCKS"
wait_for_height b "$COMMON_BLOCKS"
wait_for_tip b "$(cli a getbestblockhash)"
balance_before=$(balance_grains a)
payment=$((balance_before - FEE_ROOM))
assert_ge "$payment" "$MIN_PAYMENT" "node a has mature rewards to spend"
payee=$(cli b getnewaddress payee)

step "partition: node b goes away"
stop_node b
wait_for_connections a 0

step "node a pays $(from_grains "$payment") bux to node b and confirms it itself"
txid=$(cli a send "$payee" "$(from_grains "$payment")") || fail "node a cannot send the payment"
wait_for_pool a "$txid"
generate a 1
pay_height=$((COMMON_BLOCKS + 1))
assert_eq "$(cli a getblockcount)" "$pay_height" "height of node a"
if block_has_tx a "$pay_height" "$txid"; then
    ok "the payment is in block $pay_height of node a"
else
    fail "the payment is not in block $pay_height of node a"
fi

step "node b, isolated, builds a longer branch without the payment"
start_node_isolated b
assert_eq "$(cli b getblockcount)" "$COMMON_BLOCKS" "node b is still at the common height"
generate b "$SECRET_BLOCKS"
long_height=$((COMMON_BLOCKS + SECRET_BLOCKS))
long_tip=$(cli b getbestblockhash)
assert_eq "$(cli b getblockcount)" "$long_height" "height of node b"
assert_eq "$(cli b getconnectioncount)" "0" "node b had no peers while mining"

step "heal the partition"
stop_node b
start_node b
connect_nodes a b
wait_for_height a "$long_height"
wait_for_tip a "$long_tip"
ok "node a moved to the longer branch"
assert_eq "$(cli b getbestblockhash)" "$long_tip" "node b kept its branch"

step "the winning branch does not contain the payment"
height=$pay_height
while [ "$height" -le "$long_height" ]; do
    if block_has_tx a "$height" "$txid"; then
        fail "the payment is still in block $height of node a"
    fi
    if block_has_tx b "$height" "$txid"; then
        fail "the payment is in block $height of node b"
    fi
    height=$((height + 1))
done
ok "no block from height $pay_height to $long_height lists the payment"

step "spending the same coins a second time is refused"
if second=$(cli a send "$payee" "$(from_grains "$payment")" 2>"$WORK_DIR/second-spend.err"); then
    fail "a second payment of the same coins was accepted as $second"
fi
ok "refused: $(cat "$WORK_DIR/second-spend.err")"

step "the payment is confirmed again, once"
wait_for_pool a "$txid"
generate a 1
final_height=$((long_height + 1))
wait_for_height b "$final_height"
wait_for_tip b "$(cli a getbestblockhash)"
found=0
height=$pay_height
while [ "$height" -le "$final_height" ]; do
    if block_has_tx b "$height" "$txid"; then
        found=$((found + 1))
    fi
    height=$((height + 1))
done
assert_eq "$found" "1" "the payment appears in exactly one block of the best chain"
assert_eq "$(balance_grains b)" "$payment" "node b holds exactly the amount paid"

scenario_pass
# clean up script interpreter stack on 32-bit builds
# rename lock ordering in net
# drop ban score accounting on shutdown
# consolidate logging categories
# clarify key pool refill in the RPC path
# tidy script interpreter stack during reindex
