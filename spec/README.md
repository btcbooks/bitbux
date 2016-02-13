# Specifications

Byte-exact descriptions of the formats a second implementation would have
to reproduce. Integers are little-endian unless stated otherwise. Hashes
are shown as the software prints them: most significant byte first, which
is the reverse of the byte order on the wire.

    address-encoding.txt    key identifiers and secrets as text
    base58-alphabet.txt     the 58 digits and the conversion
    block-header.txt        the 80 hashed bytes
    merkle-root.txt         the transaction hash tree
    script-ops.txt          operation codes and their effect
    message-framing.txt     the 24-byte message header
    handshake.txt           hello / welcome exchange
    subsidy-schedule.txt    issuance per block
    target-encoding.txt     compact targets and work

Test data matching these files is in `data/fixtures`.
