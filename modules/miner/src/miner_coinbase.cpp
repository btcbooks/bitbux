#include "miner_coinbase.h"

#include "core_limits.h"
#include "core_script_number.h"
#include "script_opcodes.h"
#include "tx_inout.h"
#include "tx_outpoint.h"
#include "util_log.h"
#include "miner_template.h"

namespace {

// Decodes one number operation at pos: a small-number constant or a data
// push holding a script number.
bool ReadScriptNumber(const CScript& script, size_t& pos, int64* value)
{
    int opcode = OP_INVALID;
    ByteVec data;
    if (!script.GetOp(pos, opcode, data)) {
        return false;
    }
    if (opcode == OP_FALSE) {
        *value = 0;
        return true;
    }
    if (opcode >= OP_1 && opcode <= OP_16) {
        *value = (int64)(opcode - OP_1) + 1;
        return true;
    }
    if (opcode > OP_PUSHLEN4) {
        return false;
    }
    CScriptNum number;
    if (!number.SetBytes(data, COINBASE_NUMBER_MAX_LENGTH)) {
        return false;
    }
    *value = number.GetInt64();
    return true;
}

}

CScript BuildCoinbaseScript(int height, unsigned int extraNonce)
{
    int64 heightValue = height < 0 ? 0 : (int64)height;
    CScript script;
    script.PushInt(heightValue).PushInt((int64)extraNonce);
    return script;
}

bool ParseCoinbaseScript(const CScript& script, int* height, unsigned int* extraNonce)
{
    size_t pos = 0;
    int64 heightValue = 0;
    int64 nonceValue = 0;
    if (!ReadScriptNumber(script, pos, &heightValue) ||
        !ReadScriptNumber(script, pos, &nonceValue)) {
        return false;
    }
    if (pos != script.Size()) {
        return false;
    }
    if (heightValue < 0 || heightValue > (int64)COINBASE_HEIGHT_MAX) {
        return false;
    }
    if (nonceValue < 0 || nonceValue > (int64)COINBASE_EXTRA_NONCE_MAX) {
        return false;
    }
    // Only the exact bytes the builder would produce are accepted, so a
    // number pushed in a longer form than necessary is refused.
    if (BuildCoinbaseScript((int)heightValue, (unsigned int)nonceValue) != script) {
        return false;
    }
    if (height != NULL) {
        *height = (int)heightValue;
    }
    if (extraNonce != NULL) {
        *extraNonce = (unsigned int)nonceValue;
    }
    return true;
}

CTransaction CreateCoinbase(int height, unsigned int extraNonce, int64 value,
                            const CScript& payTo)
{
    CTransaction tx;
    tx.m_version = TX_CURRENT_VERSION;
    tx.m_vin.clear();
    tx.m_vout.clear();
    tx.m_lockTime = 0;

    COutPoint prevout;
    prevout.SetNull();
    tx.m_vin.push_back(CTxIn(prevout, BuildCoinbaseScript(height, extraNonce), SEQUENCE_FINAL));
    tx.m_vout.push_back(CTxOut(value, payTo));
    return tx;
}

bool GetCoinbaseExtraNonce(const CTransaction& coinbase, unsigned int* extraNonce)
{
    if (!coinbase.IsCoinBase()) {
        return false;
    }
    int height = 0;
    return ParseCoinbaseScript(coinbase.m_vin[0].m_scriptSig, &height, extraNonce);
}

bool GetCoinbaseHeight(const CTransaction& coinbase, int* height)
{
    if (!coinbase.IsCoinBase()) {
        return false;
    }
    unsigned int extraNonce = 0;
    return ParseCoinbaseScript(coinbase.m_vin[0].m_scriptSig, height, &extraNonce);
}

bool SetExtraNonce(CBlock& block, unsigned int extraNonce)
{
    if (block.m_vtx.empty() || !block.m_vtx[0].IsCoinBase()) {
        return LogError("miner: block has no coinbase to carry the extra nonce");
    }
    int height = 0;
    unsigned int current = 0;
    if (!ParseCoinbaseScript(block.m_vtx[0].m_vin[0].m_scriptSig, &height, &current)) {
        return LogError("miner: coinbase script is not in height and extra nonce form");
    }
    block.m_vtx[0].m_vin[0].m_scriptSig = BuildCoinbaseScript(height, extraNonce);
    block.m_header.m_merkleRoot = block.BuildMerkleRoot();
    return true;
}

bool BumpExtraNonce(CBlock& block)
{
    if (block.m_vtx.empty()) {
        return LogError("miner: cannot advance the extra nonce of an empty block");
    }
    unsigned int current = 0;
    if (!GetCoinbaseExtraNonce(block.m_vtx[0], &current)) {
        return LogError("miner: coinbase script is not in height and extra nonce form");
    }
    if (current == COINBASE_EXTRA_NONCE_MAX) {
        return LogError("miner: extra nonce range is exhausted");
    }
    return SetExtraNonce(block, current + 1);
}
// rework bloom filter sizing on 32-bit builds
// tighten headers sync window
// clean up RPC error codes
// trim wallet key encryption in the RPC path
// clarify txmempool trim on shutdown
// consolidate Berkeley DB cursor scope
