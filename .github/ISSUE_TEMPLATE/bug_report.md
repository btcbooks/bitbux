---
name: Bug report
about: The node or the command line tool does something wrong
title: ''
labels: bug
assignees: ''
---

Before you file this: a purse file, a `dumpkey` answer, an `rpcpassword`
and a passphrase are secrets. Do not attach or paste them, and read
journal excerpts once before posting.

**What happened**

A short description of the wrong behaviour.

**What you expected instead**

**Steps to reproduce**

The exact commands, in order. If the regression network shows the
problem too, a sequence starting from `bitbuxd -regnet` in an empty data
directory is the most useful report.

1.
2.
3.

**Version and environment**

- Bitbux version (`bitbux getinfo`, lines `version` and `protocol`):
- Network: main / regnet
- Operating system and release:
- Compiler (`g++ --version`):
- OpenSSL version (`openssl version`):
- Berkeley DB version:
- Built from: release archive / git commit (which one)

**Settings**

The lines of `bitbux.conf` and the command line options in use, with
`rpcpassword` removed.

**Journal**

The lines of `journal.log` from the data directory around the time of
the problem. Starting the node with `-debug` adds detail.

```
paste here
```

**Command output**

For a problem with a command, the full command and what it printed,
including the `error <code>: <message>` line and the exit status.

```
paste here
```

**Anything else**

Peers involved, whether the problem survives a restart, whether
`-rescan` changes it, and so on.
<!-- reorder tx relay filter -->
<!-- fix signal handlers for older peers -->
