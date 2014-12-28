# Bitbux

Bitbux is a peer-to-peer electronic cash system. People send digital money to
each other over the internet without a bank and without any central
authority:

* ownership is proved with public key cryptography: a coin is spent by
  signing a transaction with the key it was paid to;
* new units are issued to whoever finds a proof of work for the next block;
* a distributed ledger of blocks, shared by all nodes, orders the
  transactions and makes spending the same coin twice impossible.

A stated goal is small payments: postage on a letter, paid access to a page,
file distribution, a direct transfer between two people. Amounts are counted
in grains; one bux is 100,000,000 grains, and the fee policy charges by the
kilobyte so that an ordinary payment costs a fraction of a cent of a bux.

This repository contains the reference node `bitbuxd`, the command line
client `bitbux`, their tests, benchmarks, format specifications and
operating scenarios.

## Status

Version 0.1.0. The code has been written and type-checked but this tree has
not yet been through a full compile, link and test cycle on a Unix host. Run
`make check` and the scenarios before relying on it, and expect to fix
build errors on the first pass. Do not put value on the main network until
that has been done.

## Requirements

* a Unix-like system (Linux or a BSD) with POSIX threads and BSD sockets
* a C++ compiler accepting `-std=c++98` (g++ is the reference)
* GNU make, autoconf
* OpenSSL (libcrypto with elliptic curve support for secp256k1)
* Berkeley DB 4.6 or later with the C++ interface (`db_cxx.h`)

Nothing else. There is no dependency on any other library.

## Building

    ./scripts/bootstrap.sh      # generates ./configure with autoconf
    ./configure
    make
    make check

`./configure --with-bdb=DIR --with-openssl=DIR` points at libraries outside
the default search path. The Makefile also works without `./configure`; see
the variables at its top. Details are in `docs/build-unix.txt`.

## Running

    ./bitbuxd -daemon
    ./bitbux getinfo
    ./bitbux getnewaddress
    ./bitbux stop

The node keeps its state in `~/.bitbux`: the ledger (blocks), the purse
(keys and own transactions), the table of known peers and the journal. It
listens for peers on port 7813 and for the command client on port 7814,
the latter on the loopback address only unless configured otherwise.

For experiments use the regression network, which has a trivial proof of
work and its own ports (17813 and 17814) and data directory:

    ./bitbuxd -regnet -daemon
    ./bitbux -regnet generate 10
    ./bitbux -regnet getbalance

`examples/` has configuration files and annotated sessions, including a
script that runs two connected nodes on one machine.

## The command protocol

`bitbux` talks to `bitbuxd` over a line protocol: one request per line,
`method arg ...`, answered either by `OK <n>` and `n` lines of text or by
`ERR <code> <message>`. It can be driven by hand:

    $ printf 'getblockcount\nquit\n' | nc 127.0.0.1 7814
    OK 1
    0

The methods are listed by `bitbux help`.

## Repository layout

    modules/     the source, one directory per module, each with
                 include/ (declarations), src/ (implementation), tests/
        util       journal, time, files, paths, locks, settings, daemon
        core       256-bit integers, byte streams, serialization, amounts
        encoding   hex, base58, base58check, base64, variable integers
        crypto     hashes, keys, signatures, random numbers
        script     the script language: parser, interpreter, standard forms
        tx         transactions: checks, signing, building, fees
        block      headers, blocks, Merkle trees, block files
        pow        targets, proof of work, difficulty adjustment
        db         Berkeley DB environment, databases, cursors
        chain      block tree, best chain, reorganization, memory pool
        net        sockets, message framing, select loop, thread pool
        peer       handshake, protocol messages, address table
        keystore   plain and encrypted key stores
        wallet     the purse: keys, coin selection, sending, backup
        miner      block templates and the nonce search
        rpc        the command server and client
        app        startup, shutdown, the two entry points
    tests/       test harness and cross-module tests (tests/run_all)
    benches/     micro-benchmarks
    analysis/    static analysis configuration, sanitizer notes, fuzz drivers
    spec/        byte-exact format specifications
    docs/        design notes, formats, policies, procedures
    data/        network parameters and test fixtures
    examples/    configuration files and sample sessions
    scenarios/   scripts that run two nodes and check their behavior
    scripts/     build, lint and packaging helpers

## Conventions

The code is C++98 with no exceptions in the core: functions report failure
through return values. Serialization is binary and hand-written on top of
`CDataStream`. Networking uses BSD sockets, `select()` and POSIX threads.
`docs/coding-style.txt` has the rest.

## License

MIT. See `LICENSE` and `COPYING`.
<!-- relax chain reorg walk -->
<!-- guard coin selection loop on shutdown -->
<!-- harden hd key derivation for older peers -->
<!-- relax merkle branch build -->
<!-- clarify checkqueue batching -->

Notes on the build live under doc/.
