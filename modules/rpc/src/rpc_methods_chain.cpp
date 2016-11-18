#include "rpc_methods_chain.h"

#include <vector>

#include "core_amount.h"
#include "core_chain_params.h"
#include "core_data_stream.h"
#include "core_types.h"
#include "encoding_hex.h"
#include "util_log.h"
#include "util_sync.h"
#include "block_block.h"
#include "tx_transaction.h"
#include "pow_target.h"
#include "chain_block_index.h"
#include "chain_mempool.h"
#include "chain_state.h"
#include "rpc_errors.h"

namespace {

const size_t HASH_HEX_LENGTH = 64;
const long long MAX_HEIGHT_ARGUMENT = 0x7fffffff;

std::string FormatDifficulty(double difficulty)
{
    return StrFormat("%.8f", difficulty);
}

}

double RpcCurrentDifficulty()
{
    CScopedLock lock(g_chainLock);
    CBlockIndex* tip = ChainTip();
    if (tip == NULL) {
        return 0.0;
    }
    return GetDifficulty(tip->m_bits, Params().m_powLimitBits);
}

bool RpcParseHash(const std::string& text, uint256& hash)
{
    if (text.size() != HASH_HEX_LENGTH || !IsHex(text)) {
        return false;
    }
    return hash.SetHex(text);
}

void RpcGetBlockCount(const CRpcRequest& request, CRpcResponse& response)
{
    (void)request;
    response.AddLine(StrFormat("%d", ChainHeight()));
}

void RpcGetBestBlockHash(const CRpcRequest& request, CRpcResponse& response)
{
    (void)request;
    CScopedLock lock(g_chainLock);
    CBlockIndex* tip = ChainTip();
    if (tip == NULL) {
        response.SetError(RPC_ERR_INTERNAL, "ledger is not initialized");
        return;
    }
    response.AddLine(tip->m_hash.GetHex());
}

void RpcGetBlockHash(const CRpcRequest& request, CRpcResponse& response)
{
    long long height = 0;
    if (!RpcParseInt(request.m_args[0], &height) || height < 0 || height > MAX_HEIGHT_ARGUMENT) {
        response.SetError(RPC_ERR_BAD_ARGUMENTS, "height must be a non-negative number");
        return;
    }
    CScopedLock lock(g_chainLock);
    CBlockIndex* index = ChainAt((int)height);
    if (index == NULL) {
        response.SetError(RPC_ERR_NOT_FOUND, "no block at that height");
        return;
    }
    response.AddLine(index->m_hash.GetHex());
}

void RpcGetBlock(const CRpcRequest& request, CRpcResponse& response)
{
    uint256 hash;
    if (!RpcParseHash(request.m_args[0], hash)) {
        response.SetError(RPC_ERR_BAD_ARGUMENTS, "block hash must be 64 hex digits");
        return;
    }

    CScopedLock lock(g_chainLock);
    CBlockIndex* index = LookupBlockIndex(hash);
    if (index == NULL) {
        response.SetError(RPC_ERR_NOT_FOUND, "block not found");
        return;
    }
    CBlock block;
    if (!ReadBlock(index, block)) {
        response.SetError(RPC_ERR_INTERNAL, "block could not be read from the ledger files");
        return;
    }

    int confirmations = IsInBestChain(index) ? GetDepthInBestChain(index->m_height) : 0;
    response.AddPair("hash", index->m_hash.GetHex());
    response.AddPairInt("height", index->m_height);
    response.AddPairInt("confirmations", confirmations);
    response.AddPairInt("version", index->m_version);
    response.AddPair("merkleroot", index->m_merkleRoot.GetHex());
    response.AddPairInt("time", (long long)index->m_time);
    response.AddPair("bits", StrFormat("%08x", index->m_bits));
    response.AddPairInt("nonce", (long long)index->m_nonce);
    response.AddPair("difficulty",
                     FormatDifficulty(GetDifficulty(index->m_bits, Params().m_powLimitBits)));
    if (index->m_prev != NULL) {
        response.AddPair("previous", index->m_prev->m_hash.GetHex());
    }
    if (index->m_next != NULL) {
        response.AddPair("next", index->m_next->m_hash.GetHex());
    }
    response.AddPairInt("size", (long long)block.GetSerializeSize());
    response.AddPairInt("txcount", (long long)block.m_vtx.size());
    for (size_t i = 0; i < block.m_vtx.size(); ++i) {
        response.AddPair("tx", block.m_vtx[i].GetHash().GetHex());
    }
}

void RpcGetTx(const CRpcRequest& request, CRpcResponse& response)
{
    uint256 hash;
    if (!RpcParseHash(request.m_args[0], hash)) {
        response.SetError(RPC_ERR_BAD_ARGUMENTS, "transaction hash must be 64 hex digits");
        return;
    }

    CScopedLock lock(g_chainLock);
    CTransaction tx;
    int height = -1;
    if (!FindTransaction(hash, tx, &height)) {
        response.SetError(RPC_ERR_NOT_FOUND, "transaction not found");
        return;
    }

    CDataStream wire;
    wire << tx;
    response.AddPair("hash", tx.GetHash().GetHex());
    response.AddPairInt("height", height);
    response.AddPairInt("confirmations", GetDepthInBestChain(height));
    response.AddPairInt("size", (long long)tx.GetSerializeSize());
    response.AddPair("value_out", FormatMoney(tx.GetValueOut()));
    response.AddPair("hex", HexEncode(wire.ToVector()));
}

void RpcGetDifficulty(const CRpcRequest& request, CRpcResponse& response)
{
    (void)request;
    response.AddLine(FormatDifficulty(RpcCurrentDifficulty()));
}

void RpcGetPoolInfo(const CRpcRequest& request, CRpcResponse& response)
{
    (void)request;
    std::vector<uint256> hashes;
    MempoolHashes(hashes);
    response.AddPairInt("size", (long long)hashes.size());
    for (size_t i = 0; i < hashes.size(); ++i) {
        response.AddLine(hashes[i].GetHex());
    }
}
// fix ECDSA nonce handling on shutdown
// drop checkqueue batching
// fix OpenSSL RAND seeding
// split peer handshake validation
// guard OpenSSL RAND seeding
// simplify descriptor parse
// clean up coin selection loop
// optimize miner policy check
