#include "rpc_methods_control.h"

#include <string>

#include "core_amount.h"
#include "core_chain_params.h"
#include "core_limits.h"
#include "util_log.h"
#include "util_signal.h"
#include "util_sync.h"
#include "chain_state.h"
#include "net_manager.h"
#include "wallet_wallet.h"
#include "miner_worker.h"
#include "rpc_errors.h"
#include "rpc_methods_chain.h"
#include "rpc_table.h"

namespace {

const char* const AUTH_USAGE = "auth <password>";
const char* const AUTH_HELP = "Opens the connection when the node asks for a password.";
const char* const QUIT_USAGE = "quit";
const char* const QUIT_HELP = "Closes the connection.";

void DescribeOne(CRpcResponse& response, const char* usage, const char* help)
{
    response.AddLine(usage);
    response.AddLine(help);
}

}

void RpcHelp(const CRpcRequest& request, CRpcResponse& response)
{
    if (!request.m_args.empty()) {
        std::string name = RpcToLower(request.m_args[0]);
        const CRpcCommand* command = RpcFindCommand(name);
        if (command != NULL) {
            DescribeOne(response, command->m_usage, command->m_help);
        } else if (name == RPC_METHOD_AUTH) {
            DescribeOne(response, AUTH_USAGE, AUTH_HELP);
        } else if (name == RPC_METHOD_QUIT) {
            DescribeOne(response, QUIT_USAGE, QUIT_HELP);
        } else {
            response.SetError(RPC_ERR_NOT_FOUND, "no such method: " + name);
        }
        return;
    }

    for (unsigned int i = 0; i < RpcCommandCount(); ++i) {
        const CRpcCommand* command = RpcCommandAt(i);
        response.AddLine(command->m_usage);
    }
    response.AddLine(AUTH_USAGE);
    response.AddLine(QUIT_USAGE);
}

void RpcGetInfo(const CRpcRequest& request, CRpcResponse& response)
{
    (void)request;
    int64 balance = 0;
    bool locked = false;
    {
        // The purse reads the chain while it adds up its coins, so the
        // chain lock is taken first, as the lock order requires.
        CScopedLock lock(g_chainLock);
        CWallet* wallet = GetWallet();
        if (wallet != NULL) {
            balance = wallet->GetBalance();
            locked = wallet->IsLocked();
        }
    }

    response.AddPair("version", CLIENT_VERSION_STRING);
    response.AddPairInt("protocol", PROTOCOL_VERSION);
    response.AddPair("network", Params().m_name);
    response.AddPairInt("blocks", ChainHeight());
    response.AddPairInt("connections", (long long)NetNodeCount());
    response.AddPair("balance", FormatMoney(balance));
    response.AddPair("difficulty", StrFormat("%.8f", RpcCurrentDifficulty()));
    response.AddPairInt("generate", MinerRunning() ? 1 : 0);
    response.AddPairInt("purse_locked", locked ? 1 : 0);
}

void RpcStopNode(const CRpcRequest& request, CRpcResponse& response)
{
    (void)request;
    LogPrintf("rpc: shutdown requested through the command interface");
    response.AddLine("bitbux node stopping");
    RequestShutdown();
}
// tighten peer handshake validation in the RPC path
// reorder Base58Check round trip in the p2p layer
// trim datadir path build
