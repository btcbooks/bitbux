# Examples

Configuration files, a script and annotated sessions that show how the
two programs are used: the node `bitbuxd` and the command line tool
`bitbux`.

| File | What it is |
| --- | --- |
| `bitbux.conf.example` | Every setting with its default and a short explanation. Copy it to `bitbux.conf` in the data directory and edit. |
| `node-a.conf`, `node-b.conf` | Settings for two regression network nodes on one machine. Node B connects to node A. |
| `run-two-nodes.sh` | Starts both nodes with those settings in temporary directories, waits until they are connected, prints what they report and stops them. |
| `session-getinfo.txt` | Looking at a running node: overview, blocks, peers, addresses, error reporting. |
| `session-send.txt` | Paying from one node to another, fees, refusals, protecting and backing up the purse. |
| `session-mining.txt` | Generating blocks on the regression network and switching background generation. |

The three `session-*.txt` files are illustrative transcripts written by
hand. They show which commands exist and what their answers look like;
the hashes, addresses and amounts in them are example values, not
recorded output. `bitbux help` on a running node prints the
authoritative list of commands.

## Two programs, one configuration

`bitbuxd` is the node. It keeps the ledger, talks to other nodes, holds
the purse and listens for commands on a local port. `bitbux` sends one
command to a running node and prints the answer:

    bitbuxd -daemon
    bitbux getinfo
    bitbux getnewaddress
    bitbux stop

Both read `bitbux.conf` from the data directory (`~/.bitbux` unless
`-datadir=<dir>` is given), so the tool finds the command port and the
password of the node without further options. Options that select the
data directory, the configuration file or the network (`-datadir`,
`-conf`, `-regnet`) must be the same for both programs and come before
the command:

    bitbux -datadir=/srv/bux -regnet getblockcount

Answers go to standard output, one item per line. When the node reports
an error, the tool prints `error <code>: <message>` to standard error
and exits with status 1. When the node cannot be reached it exits with
status 2.

## The regression network

`-regnet` (or `regnet=1`) selects a private network meant for trying
things out: blocks are found instantly with `bitbux generate <count>`, a
block reward can be spent after 5 further blocks, addresses start with
`b`, the default ports are 17813 and 17814, and the data lives in the
`regnet` directory below the data directory. Nothing done there touches
the main network.

## Running the two-node example

Build the programs in the top directory, then:

    sh examples/run-two-nodes.sh

The script prints the connection count and the `getinfo` and
`getpeerinfo` answers of both nodes and exits with status 0 when the two
found each other. It uses the local ports 28813, 28814, 28823 and 28824
and removes its temporary directories when it ends. `BITBUXD` and
`BITBUX` in the environment point it at programs elsewhere.

To keep two such nodes running and talk to them by hand:

    mkdir -p /tmp/bux-a /tmp/bux-b
    cp examples/node-a.conf /tmp/bux-a/bitbux.conf
    cp examples/node-b.conf /tmp/bux-b/bitbux.conf
    ./bitbuxd -datadir=/tmp/bux-a -conf=/tmp/bux-a/bitbux.conf -daemon
    ./bitbuxd -datadir=/tmp/bux-b -conf=/tmp/bux-b/bitbux.conf -daemon
    ./bitbux -datadir=/tmp/bux-a -conf=/tmp/bux-a/bitbux.conf generate 6
    ./bitbux -datadir=/tmp/bux-b -conf=/tmp/bux-b/bitbux.conf getblockcount
    ./bitbux -datadir=/tmp/bux-a -conf=/tmp/bux-a/bitbux.conf stop
    ./bitbux -datadir=/tmp/bux-b -conf=/tmp/bux-b/bitbux.conf stop

`session-send.txt` continues from this set-up.

## A note on the passwords in the example files

`node-a.conf` and `node-b.conf` contain `rpcpassword` values that are
plainly examples. They are fine for throwaway nodes bound to 127.0.0.1.
For a node that holds value, choose a long random password, keep
`bitbux.conf` readable by its owner only, and leave `rpcbind` and
`rpcallowip` at their loopback defaults unless you have a reason not to.

More complete end-to-end runs (partitions, competing branches, purse
restore) are under `scenarios/`.
<!-- rework ban score accounting in the p2p layer -->
