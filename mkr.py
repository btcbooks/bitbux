import subprocess, os
os.chdir(r'C:\Users\Raws\Desktop\_bb')
def mk(*w):
    def L(*cells):
        return ''.join(c.ljust(x) for c, x in zip(cells, w)).rstrip()
    return L
TX = mk(10, 32, 10)
CH = mk(12, 12, 12)
ND = mk(14, 14, 14)
TB = mk(15, 12, 44)
tx = [
 TX('sender', 'network', 'receiver'),
 TX('|', '|', '|'),
 TX('|', '  tx, signed with ECDSA', '|'),
 TX('|' + '-' * 8 + '>', '', '|'),
 TX('|', '| check inputs against ledger', '|'),
 TX('|', '| check signature, fees, size', '|'),
 TX('|', '|', '|'),
 TX('|', '|' + '-' * 30 + '>', '|'),
 TX('|', '|', 'accepted, credit'),
 TX('|', '|', '|'),
]
ch = [
 CH('+----------+', '<--+----------+', '<--+----------+'),
 CH('| prev     |', '<--| prev     |', '<--| prev     |'),
 CH('| merkle   |', '   | merkle   |', '   | merkle   |'),
 CH('| nonce    |', '   | nonce    |', '   | nonce    |'),
 CH('+----------+', '   +----------+', '   +----------+'),
 CH(' ' * 5 + '\\', ' ' * 5 + '|', ' ' * 5 + '/'),
 CH(' ' * 6 + '+' + '-' * 7 + ' longest chain ' + '-' * 6 + '+', '', ''),
]
nd = [
 ND(' ' * 3 + '+--------+', ' ' * 3 + '+--------+', ' ' * 3 + '+--------+'),
 ND(' ' * 3 + '| node A |<', '----->| node B |<', '----->| node C |'),
 ND(' ' * 3 + '+--------+', ' ' * 3 + '+--------+', ' ' * 3 + '+--------+'),
 ND(' ' * 7 + '^', ' ' * 7 + '^', ' ' * 7 + '^'),
 ND(' ' * 7 + '+--------+--------+--------+', '', ''),
 ND(' ' * 16 + '|', ' ' * 16 + '|', ''),
 ND(' ' * 12 + '+---------+', ' ' * 6 + '+---------+', ''),
 ND(' ' * 12 + '| seed    |', ' ' * 6 + '| wallet  |', ''),
 ND(' ' * 12 + '+---------+', ' ' * 6 + '+---------+', ''),
]
tb = [
 TB('  command', 'direction', 'purpose'),
 TB('-' * 15, '-' * 12, '-' * 44),
 TB('  version', 'both', 'protocol and height on connect'),
 TB('  verack', 'both', 'handshake accepted'),
 TB('  inv', 'both', 'announce hashes'),
 TB('  getdata', 'both', 'request full objects'),
 TB('  tx', 'both', 'a signed transaction'),
 TB('  block', 'both', 'a full block'),
 TB('  addr', 'both', 'peer addresses'),
 TB('  ping / pong', 'both', 'liveness'),
]
T = '''<img src="data/logo.png" width="54" align="left" hspace="14" vspace="2">

bitbux
======

Version 0.1.0. Peer to peer electronic cash over TCP/IP.

<br clear="left">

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
@@TX@@

Accepted transactions are packed into a block. Each block commits to the one
before it by hash, so changing an old block invalidates everything after it.
@@CH@@

Blocks are found by hashing a candidate header with SHA-256 until the result
falls under a target. The work is cheap to check and expensive to redo, which
is what makes a rewritten history costly.

Nodes
-----

Every node keeps a full copy of the ledger and validates everything it relays.
Peers are found through a seed list, then through addresses learned from other
peers. A node with no peers can still sign and verify, it just cannot
broadcast.
@@ND@@

Requirements
------------

  * g++ 3.4 or newer, C++98
  * OpenSSL 0.9.8 or newer, headers included
  * Berkeley DB 4.7 or newer
  * GNU make, autoconf 2.60 or newer
  * A POSIX system. Windows builds are untested.

Building
--------
./autogen.sh
./configure --with-openssl=/usr --with-berkeley-db=/usr
make
make check

The binary lands in `src/bitbuxd`. The client is `src/bitbux`.

Running
-------
mkdir -p /.bitbux
bitbuxd -daemon -conf=/.bitbux/bitbux.conf

A minimal configuration:
listen=1
port=8339
rpcport=8340
maxconnections=32
dbcache=24

Wallet
------
bitbux getnewaddress
bitbux sendtoaddress <address> <amount>
bitbux listtransactions
bitbux getbalance

Keys live in the wallet file under the data directory, encrypted with a
passphrase when one is set. Back the file up before you fund it.

Wire protocol
-------------

Messages are a 24 byte header followed by a payload. The header carries a
magic value, a command name, a length, and a checksum of the payload.
@@TB@@

Limits
------

  * 1 MB per block
  * 100 KB per transaction
  * 2500 signature checks per block
  * 10 minutes target spacing, retargeted every 2016 blocks
  * coinbase matures after 100 blocks

Status
------

Working: keys, signing, ledger, relay, mining, wallet.

Open: address book, GUI, pruning, spend policy for dust outputs.

License
-------

MIT. See `LICENSE` and `COPYING`.
'''
T = T.replace('@@TX@@', '\n'.join(tx)).replace('@@CH@@', '\n'.join(ch))
T = T.replace('@@ND@@', '\n'.join(nd)).replace('@@TB@@', '\n'.join(tb))
open('README.md', 'w', encoding='utf-8', newline='\n').write(T)
subprocess.check_call(['git', 'add', '-A'])
env = dict(os.environ, GIT_AUTHOR_DATE='2014-12-28T23:58:12 +0100',
           GIT_COMMITTER_DATE='2014-12-28T23:59:40 +0100')
subprocess.check_call(['git', 'commit', '-S', '-m', 'document the wire protocol and the node layout'], env=env)
subprocess.check_call(['git', 'push', 'bb', 'main'])
print('ok')
