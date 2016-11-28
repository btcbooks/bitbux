# Scenarios

End-to-end checks that run real `bitbuxd` processes on the regression
network and drive them with the `bitbux` command line tool. Each script
starts its own nodes in a temporary directory, on local ports, states
what it expects, and prints `PASS: <name>` and exits with status 0 only
when every expectation held. The first broken expectation prints
`FAIL: <name>: <reason>` together with the last journal lines of every
node and exits with status 1. The nodes are stopped and the directories
removed in every case, also after Ctrl-C.

The unit tests under `tests/` and `modules/*/tests/` check the parts in
isolation; these scripts check that the parts work together across
processes: block relay, branch selection, the memory pool, the purse and
the command protocol.

## What each scenario proves

| Script | Situation | What must hold |
| --- | --- | --- |
| `partition-and-reorg.sh` | Two unconnected nodes mine 3 and 5 blocks, then meet. | Both end on the 5-block branch; the shorter branch and its rewards are abandoned; later blocks flow both ways. |
| `stale-tip.sh` | Both nodes mine a block at height 1, then meet. | With equal work each keeps the block it saw first; the next block decides, and the loser's block becomes stale. |
| `orphan-chain.sh` | A node hears about a block whose parent it does not have. | It asks for the missing ancestors and connects the whole chain in order. |
| `double-spend-attempt.sh` | A payment is confirmed on one side of a partition while the other side builds a longer branch without it. | The longer branch wins and does not contain the payment; spending the same coins again is refused; the payment is confirmed again exactly once. |
| `wallet-restore.sh` | A purse is backed up with `backuppurse`; a new node starts with the backup and an empty ledger. | After fetching the chain from a peer the restored purse has the same balance and address, and can spend. |
| `fee-escalation.sh` | The same payment is sent three times with `settxfee` raised each time. | The fee read back from the balances grows with the setting and is a multiple of the rate; the receiver gets every payment in full. |
| `peer-churn.sh` | One node is stopped and restarted repeatedly while the other mines. | The running node notices each departure and stays responsive; the returning node catches up every time and keeps its purse. |

`lib.sh` is not a scenario. It holds the functions the scripts share:
`start_node`, `start_node_isolated`, `stop_node`, `cli`, `wait_for_rpc`,
`wait_for_height`, `wait_for_tip`, `wait_for_connections`,
`wait_for_pool`, `connect_nodes`, `assert_eq`, `assert_ne`, `assert_ge`,
`fail`, `cleanup` and a few helpers for amounts. Its header describes
them.

## Requirements

- `bitbuxd` and `bitbux` built in the top directory (`./configure && make`),
  or their paths in the environment variables `BITBUXD` and `BITBUX`.
- A POSIX shell with `mktemp`, `grep`, `sed`, `cut` and `tail`.
- Free local TCP ports starting at 29000. Every node takes ten port
  numbers; no scenario uses more than three nodes. Nothing listens on
  anything but 127.0.0.1.
- A system clock that is not earlier than the time of the first block
  (2026-12-17 00:00:00 UTC); blocks dated too far ahead of the clock are
  not accepted.
- No network access and no existing data directory. The scripts never
  touch `~/.bitbux`.

## Running

One scenario:

    sh scenarios/partition-and-reorg.sh

All of them, stopping at the first failure:

    for s in scenarios/*.sh; do
        case $s in */lib.sh) continue ;; esac
        sh "$s" || exit 1
    done

Each scenario takes from a few seconds to about a minute.

## Environment

| Variable | Default | Meaning |
| --- | --- | --- |
| `BITBUXD` | `../bitbuxd` next to this directory | node program |
| `BITBUX` | `../bitbux` next to this directory | command line tool |
| `BITBUX_PORT_BASE` | `29000` | first local port; change it to run two scenarios at once |
| `BITBUX_TIMEOUT` | `60` | seconds to wait for an expected state before failing |
| `BITBUX_KEEP` | `0` | `1` keeps the temporary data directories for inspection |
| `TMPDIR` | `/tmp` | where the temporary directory is created |
| `ROUNDS` | `4` | number of restarts in `peer-churn.sh` |

## How the nodes are run

Every node is started as

    bitbuxd -datadir=<tmp>/node-<name> -regnet -port=<p> -bind=127.0.0.1 \
            -listen=1 -rpcport=<p+1> -rpcbind=127.0.0.1 -rpcpassword=<per run>

and stays in the foreground of a background job of the script, so that
the script can wait for it. Its console output goes to `console.log` in
its data directory. Commands are sent with the same `-datadir`, `-regnet`,
`-rpcport` and `-rpcpassword` options.

Two ways of separating nodes are used. Nodes that must never have met
are simply started without `addnode`; in a fresh directory a node knows
no addresses. A node that must be cut off after sharing history with
another one is restarted with `-listen=0` and `-connect` pointing at a
port nobody listens on, which keeps it from accepting or finding peers
whatever its address table says.

Blocks are produced with `generate`, which exists for the regression
network: its proof of work is trivial, a block reward is 40 bux and can
be spent after 5 further blocks.

## Writing a new scenario

    #!/bin/sh
    set -eu
    SCENARIO_DIR=$(cd "$(dirname "$0")" && pwd)
    . "$SCENARIO_DIR/lib.sh"
    scenario_begin "my-scenario"

    start_node a
    start_node b
    connect_nodes a b
    generate a 2
    wait_for_height b 2
    assert_eq "$(cli b getbestblockhash)" "$(cli a getbestblockhash)" "same best block"

    scenario_pass

Wait for a state with the `wait_for_` functions instead of sleeping, and
give every assertion a sentence that reads well after `ok:` and `FAIL:`.
Call `start_node` and `prepare_node` directly, never inside `$( )`.
<!-- harden RPC error codes -->
<!-- relax fee estimation sample -->
