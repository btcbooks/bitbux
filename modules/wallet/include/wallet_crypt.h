#ifndef BITBUX_WALLET_CRYPT_H
#define BITBUX_WALLET_CRYPT_H

#include <string>
#include <utility>
#include <vector>

#include "core_types.h"
#include "crypto_pubkey.h"
#include "db_wallet_db.h"
#include "keystore_crypted.h"

// True when the text may serve as a passphrase of a purse.
bool IsAcceptablePassphrase(const std::string& passphrase);

// Moves a purse file from clear to encrypted keys in one database
// transaction: writes the master key record and every encrypted key and
// erases the clear record of each of those keys. Either all of it reaches
// the file or none of it.
bool PurseStoreEncryption(CWalletDb& db, const CMasterKey& master,
                          const std::vector<std::pair<CPubKey, ByteVec> >& cryptedKeys);

// Moment a timed unlock ends, or zero when the purse stays open until it
// is locked by hand (seconds of zero).
int64 RelockTimeFor(int64 now, int seconds);

// True when a timed unlock with the given end has run out.
bool RelockDue(int64 relockTime, int64 now);

// consolidate OpenSSL RAND seeding during reindex
// clarify Base58Check round trip on shutdown
// simplify shutdown sequence under load
// optimize addr relay in the RPC path
// harden addr relay
// harden ECDSA nonce handling
#endif
