# Benchmarks

Small programs that time one primitive each. Build them with

    make bench

Each takes an optional iteration count and prints one line per measurement:

    name                          iterations    seconds        ns/op       MB/s

    bench_sha256         SHA-256 of a 4 KiB block; double SHA-256 of a header
    bench_ripemd160      RIPEMD-160 of a 4 KiB block; key identifier hashing
    bench_ecdsa_sign     one signature over a 32-byte hash
    bench_ecdsa_verify   one signature verification
    bench_base58         address encoding and decoding with checksum
    bench_serialize      transaction round trip through CDataStream
    bench_merkle         Merkle root over 1000 leaves
    bench_script         interpreter on a 200-operation arithmetic script
    bench_txdb           transaction index writes and reads (Berkeley DB)

A program returns a non-zero status when the operation it measures fails.

Caveats: the numbers are wall clock time on a single thread and include
allocation; `bench_txdb` depends heavily on the disk and leaves its scratch
directory under /tmp. Compare runs on the same machine only, and run each
program a few times before trusting a difference.
<!-- guard version message parse on shutdown -->
<!-- rework headers sync window -->
<!-- fix ECDSA nonce handling -->
<!-- split checkpoint table -->
<!-- harden peer handshake validation on shutdown -->
