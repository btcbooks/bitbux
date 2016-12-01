#!/bin/sh
# Purse backup and restore.
#
# Node b receives a payment and writes a backup of its purse with
# "backuppurse". Node b is then stopped for good. A new node c starts in
# a fresh data directory whose purse file is the backup; it has no ledger
# and fetches every block from node a. Once it has caught up, the
# restored purse must show the same balance, know the same address, and
# be able to spend.

set -eu
SCENARIO_DIR=$(cd "$(dirname "$0")" && pwd)
. "$SCENARIO_DIR/lib.sh"
scenario_begin "wallet-restore"

# Blocks mined before the payment, enough for node a to have mature
# rewards.
FUNDING_BLOCKS=10
PAYMENT="7.5"
SPEND_BACK="2"
PURSE_FILE="purse.dat"
REWARD=$((40 * COIN))

step "node a funds itself and pays node b"
start_node a
start_node b
connect_nodes a b
generate a "$FUNDING_BLOCKS"
wait_for_height b "$FUNDING_BLOCKS"
address_b=$(cli b getnewaddress restore-test)
txid=$(cli a send "$address_b" "$PAYMENT") || fail "node a cannot pay node b"
wait_for_pool a "$txid"
generate a 1
chain_height=$((FUNDING_BLOCKS + 1))
wait_for_height b "$chain_height"
balance_b=$(balance_grains b)
assert_eq "$balance_b" "$(to_grains "$PAYMENT")" "node b received the payment"

step "back up the purse of node b, then stop node b for good"
backup="$WORK_DIR/purse-backup.dat"
cli b backuppurse "$backup" >/dev/null || fail "node b cannot write the backup"
if [ ! -s "$backup" ]; then
    fail "the backup file $backup is missing or empty"
fi
ok "backup written"
stop_node b

step "start node c in a fresh directory with the backup as its purse"
prepare_node c
net_dir_c=$(node_net_dir c)
mkdir -p "$net_dir_c"
cp "$backup" "$net_dir_c/$PURSE_FILE"
chmod 600 "$net_dir_c/$PURSE_FILE"
start_node c -rescan
assert_eq "$(cli c getblockcount)" "0" "node c starts without a ledger"
connect_nodes a c
wait_for_height c "$chain_height"
wait_for_tip c "$(cli a getbestblockhash)"
ok "node c fetched the chain from node a"

step "the restored purse matches the one that was backed up"
assert_eq "$(balance_grains c)" "$balance_b" "balance of the restored purse"
if cli c listaddresses | grep "^$address_b " >/dev/null; then
    ok "the restored purse lists the address with its label"
else
    fail "the restored purse does not list $address_b"
fi
if cli c validateaddress "$address_b" | grep '^mine=1$' >/dev/null; then
    ok "the address belongs to the restored purse"
else
    fail "the restored purse does not own $address_b"
fi

step "the restored secrets can sign: node c pays node a back"
address_a=$(cli a getnewaddress refund)
balance_a_before=$(balance_grains a)
back_txid=$(cli c send "$address_a" "$SPEND_BACK") || fail "node c cannot spend from the restored purse"
wait_for_pool a "$back_txid"
generate a 1
wait_for_height c $((chain_height + 1))
remaining=$(balance_grains c)
upper=$((balance_b - $(to_grains "$SPEND_BACK")))
lower=$((upper - COIN / 100))
if [ "$remaining" -lt "$upper" ] && [ "$remaining" -ge "$lower" ]; then
    ok "node c is left with $(from_grains "$remaining") bux: the payment and a small fee are gone"
else
    fail "node c is left with $(from_grains "$remaining") bux, expected just under $(from_grains "$upper")"
fi
# One more reward of node a matured with the new block as well.
assert_eq "$(balance_grains a)" "$((balance_a_before + REWARD + $(to_grains "$SPEND_BACK")))" "node a received the refund"

scenario_pass
# optimize fee estimation sample
# clarify descriptor parse
# rework datadir path build
# guard lock ordering in net
# harden peer handshake validation for older peers
# fix script cache during reindex
# guard script cache under load
