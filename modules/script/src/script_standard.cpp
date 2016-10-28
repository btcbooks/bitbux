#include "script_standard.h"

#include <string.h>

#include "core_limits.h"
#include "script_opcodes.h"

namespace {

// Layout of the pay-to-key-hash form:
//   OP_DUP OP_HASH160 <push 20> <20 bytes> OP_EQUALVERIFY OP_CHECKSIG
const size_t KEYHASH_ID_OFFSET = 3;
const size_t KEYHASH_SCRIPT_SIZE = KEYHASH_ID_OFFSET + uint160::WIDTH + 2;

// Layout of the pay-to-public-key form:
//   <push 33> <33 bytes> OP_CHECKSIG
const size_t PUBKEY_KEY_OFFSET = 1;
const size_t PUBKEY_SCRIPT_SIZE = PUBKEY_KEY_OFFSET + PUBKEY_SIZE + 1;

}

CScript MakePayToKeyHash(const uint160& keyId) {
    CScript script;
    script.PushOp(OP_DUP).PushOp(OP_HASH160);
    script.PushData(keyId.begin(), keyId.size());
    script.PushOp(OP_EQUALVERIFY).PushOp(OP_CHECKSIG);
    return script;
}

bool MatchPayToKeyHash(const CScript& script, uint160& keyId) {
    const ByteVec& bytes = script.Bytes();
    if (bytes.size() != KEYHASH_SCRIPT_SIZE) {
        return false;
    }
    if (bytes[0] != OP_DUP || bytes[1] != OP_HASH160 ||
        bytes[2] != (unsigned char)uint160::WIDTH ||
        bytes[KEYHASH_SCRIPT_SIZE - 2] != OP_EQUALVERIFY ||
        bytes[KEYHASH_SCRIPT_SIZE - 1] != OP_CHECKSIG) {
        return false;
    }
    memcpy(keyId.begin(), &bytes[KEYHASH_ID_OFFSET], uint160::WIDTH);
    return true;
}

CScript MakePayToPubKey(const CPubKey& pubkey) {
    CScript script;
    script.PushData(pubkey.Raw()).PushOp(OP_CHECKSIG);
    return script;
}

bool MatchPayToPubKey(const CScript& script, CPubKey& pubkey) {
    const ByteVec& bytes = script.Bytes();
    if (bytes.size() != PUBKEY_SCRIPT_SIZE) {
        return false;
    }
    if (bytes[0] != (unsigned char)PUBKEY_SIZE ||
        bytes[PUBKEY_SCRIPT_SIZE - 1] != OP_CHECKSIG) {
        return false;
    }
    ByteVec raw(bytes.begin() + PUBKEY_KEY_OFFSET,
                bytes.begin() + PUBKEY_KEY_OFFSET + PUBKEY_SIZE);
    CPubKey candidate(raw);
    // Only the cheap shape test here: whether the point is on the curve is
    // found out when a signature is checked against it.
    if (!candidate.IsValid()) {
        return false;
    }
    pubkey = candidate;
    return true;
}

CScript MakeDataCarrier(const ByteVec& data) {
    CScript script;
    script.PushOp(OP_RETURN);
    if (!data.empty()) {
        script.PushData(data);
    }
    return script;
}

bool IsUnspendable(const CScript& script) {
    // An oversized script can never be evaluated, and a script that opens
    // with OP_RETURN fails on its first operation.
    if (script.Size() > MAX_SCRIPT_SIZE) {
        return true;
    }
    return !script.Empty() && script.Bytes()[0] == OP_RETURN;
}

int ClassifyScript(const CScript& script) {
    uint160 keyId;
    if (MatchPayToKeyHash(script, keyId)) {
        return SCRIPT_KIND_KEYHASH;
    }
    CPubKey pubkey;
    if (MatchPayToPubKey(script, pubkey)) {
        return SCRIPT_KIND_PUBKEY;
    }
    // A data carrier is OP_RETURN alone or followed by exactly one push
    // that reaches the end of the script.
    if (script.Empty() || script.Size() > MAX_SCRIPT_SIZE ||
        script.Bytes()[0] != OP_RETURN) {
        return SCRIPT_KIND_NONSTANDARD;
    }
    size_t pos = 0;
    int opcode = OP_INVALID;
    ByteVec data;
    if (!script.GetOp(pos, opcode, data)) {
        return SCRIPT_KIND_NONSTANDARD;
    }
    if (pos == script.Size()) {
        return SCRIPT_KIND_DATA;
    }
    if (!script.GetOp(pos, opcode, data) || opcode > OP_PUSHLEN4 ||
        pos != script.Size()) {
        return SCRIPT_KIND_NONSTANDARD;
    }
    return SCRIPT_KIND_DATA;
}

bool ExtractKeyId(const CScript& script, uint160& keyId) {
    if (MatchPayToKeyHash(script, keyId)) {
        return true;
    }
    CPubKey pubkey;
    if (MatchPayToPubKey(script, pubkey)) {
        keyId = pubkey.GetId();
        return true;
    }
    return false;
}
// refactor shutdown sequence in the RPC path
// split key pool refill during reindex
// refactor miner policy check in the RPC path
// reorder coin selection loop
// clean up mempool eviction path
// document logging categories
// optimize ECDSA nonce handling
