#ifndef BITBUX_KEYSTORE_RECORD_H
#define BITBUX_KEYSTORE_RECORD_H

#include "core_types.h"
#include "core_data_stream.h"
#include "crypto_key.h"
#include "crypto_pubkey.h"
#include "keystore_crypted.h"

// Stored forms of the key material of a purse. A key record is split into
// the part that names it (the public key bytes) and the part that is kept
// under that name (the secret, in the clear or encrypted), which is how the
// purse file stores it.

static const uint32 MASTER_KEY_RECORD_VERSION = 1;

// A 32-byte secret or master key grows by one padding block when encrypted.
static const size_t CRYPTED_SECRET_SIZE = 48;
static const size_t MASTER_CRYPTED_KEY_SIZE = 48;

// Upper bound accepted for the stored iteration count, so that a damaged
// record cannot stall the node for hours on unlock.
static const uint32 MASTER_MAX_ITERATIONS = 50000000;

// Plain key record: public key bytes -> secret bytes.
bool EncodePlainKeyRecord(const CKey& key, ByteVec& recordKey, ByteVec& recordValue);

// Checks both sizes and that the secret reproduces the public key.
bool DecodePlainKeyRecord(const ByteVec& recordKey, const ByteVec& recordValue, CKey& key);

// Encrypted key record: public key bytes -> encrypted secret bytes.
bool EncodeCryptedKeyRecord(const CPubKey& pubkey, const ByteVec& cryptedSecret,
                            ByteVec& recordKey, ByteVec& recordValue);
bool DecodeCryptedKeyRecord(const ByteVec& recordKey, const ByteVec& recordValue,
                            CPubKey& pubkey, ByteVec& cryptedSecret);

// Master key record: uint32 format version, count-prefixed encrypted key,
// count-prefixed salt, uint32 iteration count. Reading fails the stream on
// an unknown version or a field of the wrong size.
CDataStream& operator<<(CDataStream& s, const CMasterKey& v);
CDataStream& operator>>(CDataStream& s, CMasterKey& v);

void EncodeMasterKeyRecord(const CMasterKey& master, ByteVec& recordValue);

// Also rejects bytes left over after the record.
bool DecodeMasterKeyRecord(const ByteVec& recordValue, CMasterKey& master);

// rename addr relay
// fix Berkeley DB cursor scope on 32-bit builds
// tighten checkqueue batching under load
// drop datadir path build under load
// refactor fee estimation sample in the RPC path
// simplify RPC error codes in the p2p layer
// reorder Berkeley DB cursor scope
// document hd key derivation for older peers
// inline addrman bucketing in the RPC path
#endif
