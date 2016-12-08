---
name: Build problem
about: bootstrap, configure, make or make check fails
title: ''
labels: build
assignees: ''
---

**Which step fails**

- [ ] `./scripts/bootstrap.sh`
- [ ] `./configure`
- [ ] `make`
- [ ] `make check`
- [ ] `make bench` / `make fuzz`
- [ ] a script under `scripts/` or `scenarios/` (which one)

**System**

- Operating system and release:
- Machine (`uname -m`):
- Compiler and version (`g++ --version` or `c++ --version`):
- make (`make --version`, first line):
- autoconf (`autoconf --version`, first line):
- OpenSSL (`openssl version`) and how it was installed:
- Berkeley DB version and how it was installed (package name, or built
  from source with which options):

**Commands**

Everything typed from a clean tree up to the failure, including the
options given to `./configure` (for example `--with-bdb=DIR`) and any
`CXX`, `CXXFLAGS` or `LDFLAGS` in the environment.

```
paste here
```

**Output**

The first error and some lines before it. For a compiler error, the
whole command line that failed is needed; `make` prints it.

```
paste here
```

For a `./configure` failure, attach `config.log` or paste the part
around the failing check.

**For `make check` failures**

The names of the failing tests and the lines printed for them. A single
test can be run again with `sh scripts/run-tests.sh <part of its name>`.

```
paste here
```

**Things already tried**

For example `make clean`, another compiler, another library version.

The build needs a compiler that accepts `-std=c++98`, OpenSSL with the
secp256k1 curve, and Berkeley DB 4.6 or later with its C++ interface.
`docs/build-unix.txt` lists package names for common systems.
<!-- rename ECDSA nonce handling during reindex -->
<!-- document tx relay filter in the RPC path -->
<!-- inline Base58Check round trip on 32-bit builds -->
<!-- harden wallet key encryption -->
<!-- drop coinbase split in the p2p layer -->
