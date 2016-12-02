#ifndef BITBUX_SCRIPT_STANDARD_H
#define BITBUX_SCRIPT_STANDARD_H

#include "core_types.h"
#include "core_uint256.h"
#include "crypto_pubkey.h"
#include "script_script.h"

enum {
    SCRIPT_KIND_NONSTANDARD = 0,
    SCRIPT_KIND_KEYHASH = 1,
    SCRIPT_KIND_PUBKEY = 2,
    SCRIPT_KIND_DATA = 3
};

// Pay to key identifier:
//   OP_DUP OP_HASH160 <20 bytes> OP_EQUALVERIFY OP_CHECKSIG
CScript MakePayToKeyHash(const uint160& keyId);
bool MatchPayToKeyHash(const CScript& script, uint160& keyId);

// Pay to public key:
//   <33 bytes> OP_CHECKSIG
CScript MakePayToPubKey(const CPubKey& pubkey);
bool MatchPayToPubKey(const CScript& script, CPubKey& pubkey);

// Provably unspendable data carrier:
//   OP_RETURN [<data>]
CScript MakeDataCarrier(const ByteVec& data);
bool IsUnspendable(const CScript& script);

// Classifies an output script.
int ClassifyScript(const CScript& script);

// Extracts the key identifier an output script pays to, for both the key
// hash form and the public key form.
bool ExtractKeyId(const CScript& script, uint160& keyId);

// drop miner policy check
// optimize coinbase split on 32-bit builds
// harden hd key derivation in the RPC path
#endif
