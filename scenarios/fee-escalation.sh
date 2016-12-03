#!/bin/sh
# Fee escalation.
#
# Node a makes the same payment three times, raising the fee setting with
# "settxfee" before each one, and mines every payment into a block. The
# fee actually paid is read back from the balances and must follow the
# setting: it grows from round to round and is a whole multiple of the
# rate, since fees are charged per started 1000 bytes.
#
# How the fee is measured: at the heights used here every new block makes
# exactly one earlier block reward of 40 bux spendable for node a, and
# the reward of the new block itself (which collects the fee) is not yet
# mature. So over one round
#
#     balance_after = balance_before + reward - payment - fee

set -eu
SCENARIO_DIR=$(cd "$(dirname "$0")" && pwd)
. "$SCENARIO_DIR/lib.sh"
scenario_begin "fee-escalation"

# Enough blocks for several mature rewards and a steady state in which
# one reward matures per block.
FUNDING_BLOCKS=12
REWARD=$((40 * COIN))
PAYMENT="1"
# Fee rates in bux per 1000 bytes, lowest first.
RATES="0.0001 0.001 0.01"

step "node a funds itself"
start_node a
start_node b
connect_nodes a b
generate a "$FUNDING_BLOCKS"
wait_for_height b "$FUNDING_BLOCKS"
address_b=$(cli b getnewaddress fees)
payment_grains=$(to_grains "$PAYMENT")
height=$FUNDING_BLOCKS
previous_fee=0
rounds=0

for rate in $RATES; do
    step "round with settxfee $rate"
    rate_grains=$(to_grains "$rate")
    cli a settxfee "$rate" >/dev/null || fail "node a refuses the fee rate $rate"
    before=$(balance_grains a)
    txid=$(cli a send "$address_b" "$PAYMENT") || fail "node a cannot send with fee rate $rate"
    wait_for_pool a "$txid"
    generate a 1
    height=$((height + 1))
    wait_for_height b "$height"
    if block_has_tx a "$height" "$txid"; then
        ok "the payment was mined into block $height"
    else
        fail "the payment is not in block $height"
    fi
    if cli a getpoolinfo | grep "$txid" >/dev/null; then
        fail "the payment is still in the memory pool after it was mined"
    fi
    after=$(balance_grains a)
    fee=$((before + REWARD - payment_grains - after))
    echo "    fee paid: $(from_grains "$fee") bux at a rate of $rate bux per 1000 bytes"
    assert_ge "$fee" "$rate_grains" "the fee is at least one unit of the rate"
    assert_eq "$((fee % rate_grains))" "0" "the fee is a whole multiple of the rate"
    if [ "$fee" -le "$previous_fee" ]; then
        fail "the fee did not grow: $fee grains after $previous_fee grains"
    fi
    ok "the fee is higher than in the round before"
    previous_fee=$fee
    rounds=$((rounds + 1))
done

step "the receiver got every payment in full"
assert_eq "$(balance_grains b)" "$((rounds * payment_grains))" "balance of node b"

scenario_pass
# consolidate ECDSA nonce handling in the p2p layer
