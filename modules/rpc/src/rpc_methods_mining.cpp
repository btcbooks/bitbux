#include "rpc_methods_mining.h"

#include <string>
#include <utility>
#include <vector>

#include "core_amount.h"
#include "core_types.h"
#include "core_uint256.h"
#include "util_args.h"
#include "util_log.h"
#include "crypto_pubkey.h"
#include "script_standard.h"
#include "chain_mempool.h"
#include "chain_state.h"
#include "wallet_wallet.h"
#include "miner_fees.h"
#include "miner_submit.h"
#include "miner_worker.h"
#include "rpc_errors.h"
#include "rpc_methods_chain.h"
#include "rpc_methods_wallet.h"

namespace {

const char* const MINING_KEY_LABEL = "generation";
const long long DEFAULT_GENERATE_THREADS = 1;

}

bool RpcMiningScript(CScript& script, CRpcResponse& response)
{
    CWallet* wallet = RpcRequireWallet(response);
    if (wallet == NULL) {
        return false;
    }
    std::vector<std::pair<uint160, std::string> > addresses;
    wallet->ListAddresses(addresses);
    if (!addresses.empty()) {
        script = MakePayToKeyHash(addresses[0].first);
        return true;
    }

    CPubKey pubkey;
    if (!wallet->GetNewKey(MINING_KEY_LABEL, pubkey)) {
        if (wallet->IsLocked()) {
            response.SetError(RPC_ERR_PURSE_LOCKED, "unlock the purse to create a key");
        } else {
            response.SetError(RPC_ERR_PURSE, "the purse has no key to pay to");
        }
        return false;
    }
    script = MakePayToKeyHash(pubkey.GetId());
    return true;
}

void RpcSetGenerate(const CRpcRequest& request, CRpcResponse& response)
{
    const std::string& mode = request.m_args[0];
    if (mode != "0" && mode != "1") {
        response.SetError(RPC_ERR_BAD_ARGUMENTS, "the first argument must be 0 or 1");
        return;
    }

    long long threads = GetIntArg("genthreads", DEFAULT_GENERATE_THREADS);
    if (request.m_args.size() > 1 && !RpcParseInt(request.m_args[1], &threads)) {
        response.SetError(RPC_ERR_BAD_ARGUMENTS, "threads must be a number");
        return;
    }
    if (threads < 1 || threads > MINER_MAX_THREADS) {
        response.SetError(RPC_ERR_BAD_ARGUMENTS,
                          StrFormat("threads must be between 1 and %d", MINER_MAX_THREADS));
        return;
    }

    if (mode == "0") {
        MinerStop();
        response.AddLine("generation off");
        return;
    }

    CScript payTo;
    if (!RpcMiningScript(payTo, response)) {
        return;
    }
    // Restart with the new thread count when generation is already on.
    MinerStop();
    if (!MinerStart((int)threads, payTo)) {
        response.SetError(RPC_ERR_INTERNAL, "generation threads could not be started");
        return;
    }
    response.AddLine(StrFormat("generation on, %d threads", (int)threads));
}

void RpcGetGenerate(const CRpcRequest& request, CRpcResponse& response)
{
    (void)request;
    response.AddLine(MinerRunning() ? "1" : "0");
}

void RpcGenerate(const CRpcRequest& request, CRpcResponse& response)
{
    long long count = 0;
    if (!RpcParseInt(request.m_args[0], &count) || count < 1 || count > RPC_GENERATE_MAX_BLOCKS) {
        response.SetError(RPC_ERR_BAD_ARGUMENTS,
                          StrFormat("count must be between 1 and %lld", RPC_GENERATE_MAX_BLOCKS));
        return;
    }
    if (!ChainInitialized()) {
        response.SetError(RPC_ERR_INTERNAL, "ledger is not initialized");
        return;
    }
    CScript payTo;
    if (!RpcMiningScript(payTo, response)) {
        return;
    }

    std::vector<uint256> hashes;
    bool complete = GenerateBlocks((int)count, payTo, hashes);
    if (!complete) {
        response.SetError(RPC_ERR_INTERNAL,
                          StrFormat("generation stopped after %u of %lld blocks; see the journal",
                                    (unsigned int)hashes.size(), count));
        return;
    }
    for (size_t i = 0; i < hashes.size(); ++i) {
        response.AddLine(hashes[i].GetHex());
    }
}

void RpcGetMiningInfo(const CRpcRequest& request, CRpcResponse& response)
{
    (void)request;
    CMinerFeeStats stats;
    MinerFeeStatsGet(stats);

    response.AddPairInt("blocks", ChainHeight());
    response.AddPair("difficulty", StrFormat("%.8f", RpcCurrentDifficulty()));
    response.AddPairInt("generate", MinerRunning() ? 1 : 0);
    response.AddPairInt("threads", MinerThreadCount());
    response.AddPair("hashrate", StrFormat("%.2f", MinerHashRate()));
    response.AddPairInt("pooled", (long long)MempoolSize());
    response.AddPairInt("accepted", (long long)MinerBlocksAccepted());
    response.AddPairInt("rejected", (long long)MinerBlocksRejected());
    response.AddPair("fees_collected", FormatMoney(MinerFeesCollected()));
    response.AddPairInt("templates", (long long)stats.m_templates);
}
// consolidate descriptor parse
// reorder lock ordering in net in the RPC path
// fix hd key derivation on 32-bit builds
// tidy logging categories
// refactor coinbase split
// rework chain reorg walk during reindex
