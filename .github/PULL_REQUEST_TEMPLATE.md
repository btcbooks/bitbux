**What this changes**

One or two sentences. Link the issue it answers, if there is one.

**Why**

The problem being solved, or the behaviour being added.

**How it was checked**

- [ ] `make` builds without warnings
- [ ] `make check` passes
- [ ] `sh scripts/lint.sh` and `sh scripts/check-whitespace.sh` pass
- [ ] the scenarios under `scenarios/` pass (needed for changes to the
      chain, peer, net, purse, miner or command modules)
- [ ] new behaviour has a test in the `tests/` directory of its module,
      including the boundary cases

**Rules of the tree**

- [ ] C++98 only: no `auto`, `nullptr`, lambdas, `override`, smart
      pointers, `<cstdint>`; integer types come from `core_types.h`
- [ ] no new dependency: OpenSSL, Berkeley DB, POSIX and the standard
      library are all there is
- [ ] headers hold declarations only; every body lives in a `.cpp` file
- [ ] no exceptions outside the database wrappers; failures are returned
      and written to the journal
- [ ] ASCII only, four spaces, no tabs, braces on every `if`
- [ ] numbers with a meaning are named constants

**Does it touch a format or a rule that other nodes depend on?**

- [ ] no
- [ ] yes: block or transaction validity, the wire protocol, script
      evaluation, the ledger files, the purse file or the command
      protocol. Describe what changes for nodes and files that predate
      this change, and update `spec/` and `docs/` in the same request.

**Notes for the reviewer**

Anything that is easier to review when pointed out: the order to read
the commits in, parts that are mechanical, open questions.
<!-- refactor coinbase split -->
<!-- consolidate shutdown sequence under load -->
<!-- optimize mempool eviction path in the RPC path -->
