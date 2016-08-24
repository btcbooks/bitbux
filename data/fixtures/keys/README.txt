Bitbux key fixtures
===================

key-0001.txt to key-0006.txt each hold one key pair as "name: value" lines:

  label           name used by the other fixtures ("fixture key 1" pays the
                  coinbase outputs of the regnet blocks under ../blocks/)
  derivation      how the secret was chosen
  secret_hex      the 32-byte secret, most significant byte first
  secret_main     Base58Check of the secret under version byte 153, the form
                  printed by "dumpkey" and accepted by "importkey" on the
                  main network
  secret_regnet   the same under version byte 213 (regression network)
  pubkey_hex      the 33-byte compressed public key
  keyid_hex       RIPEMD-160 of SHA-256 of the public key, 20 bytes in digest
                  order, exactly as the bytes appear in a pay-to-key-hash
                  script (70 b2 14 <keyid> 81 b4)
  address_main    Base58Check of the key id under version byte 25
  address_regnet  Base58Check of the key id under version byte 85

Base58Check of a payload is Base58(version || payload || checksum) where the
checksum is the first four bytes of the double SHA-256 of version || payload.

The same six keys are lines 1 to 6 of ../addresses.txt.

These secrets are published test material. Anything sent to their addresses
on the main network can be taken by anyone who reads this directory. Import
them only into a regression network purse:

    bitbux -regnet importkey <secret_regnet> fixture-1
# trim OpenSSL RAND seeding under load
# clarify OpenSSL RAND seeding
# tidy lock ordering in net on 32-bit builds
