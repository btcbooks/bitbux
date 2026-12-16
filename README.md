<h1 align="center">
  <img src="data/logo.png" alt="" width="64"><br>
  Bitbux
</h1>

**Version 0.1.0** — Peer to peer electronic cash over TCP/IP.

Bitbux lets two parties exchange digital money across the Internet without a
bank or a clearing house in the middle. Ownership is proved with public key
cryptography, new units are produced by proof of work, and a replicated
transaction ledger stops the same coin being spent twice.

The target use is small value traffic that card networks cannot serve: mail
postage, paid access to a page, distribution of a file, and plain transfers
between two peers.

How it works
------------

A payment is a signed message. It names the coins it spends, the amount, and
the public key that may spend the change. The receiver checks the signature
against the ledger before it credits anything.

```mermaid
sequenceDiagram
    participant S as sender
    participant N as network
    participant R as receiver
    S->>N: tx, signed with ECDSA
    Note over N: check inputs against ledger
    Note over N: check signature, fees, size
    N->>R: relay transaction
    Note over R: verify and credit
```

Accepted transactions are packed into a block. Each block commits to the one
before it by hash, so changing an old block invalidates everything after it.

```mermaid
flowchart RL
    C["block n+2<br>prev · merkle · nonce"]
    B["block n+1<br>prev · merkle · nonce"]
    A["block n<br>prev · merkle · nonce"]
    C --> B
    B --> A
```

Blocks are found by hashing a candidate header with SHA-256 until the result
falls under a target. The work is cheap to check and expensive to redo, which
is what makes a rewritten history costly.

Nodes
-----

Every node keeps a full copy of the ledger and validates everything it relays.
Peers are found through a seed list, then through addresses learned from other
peers. A node with no peers can still sign and verify, it just cannot
broadcast.

```mermaid
flowchart BT
    A["node A"] <--> B["node B"]
    B <--> C["node C"]
    S["seed"] --> A
    S --> B
    S --> C
    W["wallet"] <--> B
```

Requirements
------------

* g++ 3.4 or newer, C++98
* OpenSSL 0.9.8 or newer, headers included
* Berkeley DB 4.7 or newer
* GNU make, autoconf 2.60 or newer
* A POSIX system. Windows builds are untested.

Building
--------

```sh
./autogen.sh
./configure --with-openssl=/usr --with-berkeley-db=/usr
make
make check
```

The binary lands in `src/bitbuxd`. The client is `src/bitbux`.

Running
-------

```sh
mkdir -p ~/.bitbux
bitbuxd -daemon -conf=~/.bitbux/bitbux.conf
```

A minimal configuration:

```ini
listen=1
port=8339
rpcport=8340
maxconnections=32
dbcache=24
```

Wallet
------

```sh
bitbux getnewaddress
bitbux sendtoaddress <address> <amount>
bitbux listtransactions
bitbux getbalance
```

Keys live in the wallet file under the data directory, encrypted with a
passphrase when one is set. Back the file up before you fund it.

Wire protocol
-------------

Messages are a 24 byte header followed by a payload. The header carries a
magic value, a command name, a length, and a checksum of the payload.

| Command       | Direction | Purpose                        |
|---------------|-----------|--------------------------------|
| `version`     | both      | protocol and height on connect |
| `verack`      | both      | handshake accepted             |
| `inv`         | both      | announce hashes                |
| `getdata`     | both      | request full objects           |
| `tx`          | both      | a signed transaction           |
| `block`       | both      | a full block                   |
| `addr`        | both      | peer addresses                 |
| `ping` / `pong` | both    | liveness                       |

Limits
------

* 1 MB per block
* 100 KB per transaction
* 2500 signature checks per block
* 10 minutes target spacing, retargeted every 2016 blocks
* coinbase matures after 100 blocks

Status
------

**Working:** keys, signing, ledger, relay, mining, wallet.

**Open:** address book, GUI, pruning, spend policy for dust outputs.

License
-------
Support:
-------
BTC: **bc1qesyz9sy2wttnc2rrjpphgaxuvd7969ux9u6mt3**


MIT. See `LICENSE` and `COPYING`.
