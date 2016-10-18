#include "rpc_table.h"

#include "rpc_errors.h"
#include "rpc_methods_chain.h"
#include "rpc_methods_control.h"
#include "rpc_methods_mining.h"
#include "rpc_methods_net.h"
#include "rpc_methods_wallet.h"

namespace {

const CRpcCommand COMMANDS[] = {
    { "help", RpcHelp, 0, 1, "help [method]",
      "Lists the methods, or describes one." },
    { "getinfo", RpcGetInfo, 0, 0, "getinfo",
      "Shows the state of the node as key=value lines." },
    { "stop", RpcStopNode, 0, 0, "stop",
      "Shuts the node down." },

    { "getblockcount", RpcGetBlockCount, 0, 0, "getblockcount",
      "Prints the height of the best chain." },
    { "getbestblockhash", RpcGetBestBlockHash, 0, 0, "getbestblockhash",
      "Prints the hash of the tip of the best chain." },
    { "getblockhash", RpcGetBlockHash, 1, 1, "getblockhash <height>",
      "Prints the hash of the block of the best chain at a height." },
    { "getblock", RpcGetBlock, 1, 1, "getblock <hash>",
      "Describes a block and lists its transactions." },
    { "gettx", RpcGetTx, 1, 1, "gettx <hash>",
      "Describes a transaction of the pool or the ledger, with its wire form in hex." },
    { "getdifficulty", RpcGetDifficulty, 0, 0, "getdifficulty",
      "Prints the proof of work difficulty relative to the easiest target." },
    { "getpoolinfo", RpcGetPoolInfo, 0, 0, "getpoolinfo",
      "Prints the size of the memory pool and the hashes in it." },

    { "getconnectioncount", RpcGetConnectionCount, 0, 0, "getconnectioncount",
      "Prints the number of connected peers." },
    { "getpeerinfo", RpcGetPeerInfo, 0, 0, "getpeerinfo",
      "Prints one line per connected peer." },
    { "addnode", RpcAddNode, 1, 1, "addnode <host:port>",
      "Connects to a peer and remembers its address." },

    { "getnewaddress", RpcGetNewAddress, 0, 1, "getnewaddress [label]",
      "Creates a key in the purse and prints its address." },
    { "listaddresses", RpcListAddresses, 0, 0, "listaddresses",
      "Prints the addresses of the purse with their labels." },
    { "setlabel", RpcSetLabel, 2, 2, "setlabel <address> <label>",
      "Changes the label of an address of the purse." },
    { "validateaddress", RpcValidateAddress, 1, 1, "validateaddress <address>",
      "Tells whether an address is well formed and whether the purse owns it." },
    { "getbalance", RpcGetBalance, 0, 0, "getbalance",
      "Prints the confirmed, spendable amount of the purse in bux." },
    { "getunconfirmedbalance", RpcGetUnconfirmedBalance, 0, 0, "getunconfirmedbalance",
      "Prints the amount of the purse that is still waiting in the memory pool." },
    { "send", RpcSend, 2, 2, "send <address> <amount>",
      "Pays an amount of bux to an address and prints the transaction hash." },
    { "listtransactions", RpcListTransactions, 0, 1, "listtransactions [count]",
      "Lists the newest purse transactions, ten unless a count is given." },
    { "settxfee", RpcSetTxFee, 1, 1, "settxfee <amount>",
      "Sets the fee in bux paid per 1000 bytes of a payment." },
    { "dumpkey", RpcDumpKey, 1, 1, "dumpkey <address>",
      "Prints the secret of an address of the purse." },
    { "importkey", RpcImportKey, 1, 2, "importkey <secret> [label]",
      "Adds a secret to the purse and prints its address." },
    { "encryptpurse", RpcEncryptPurse, 1, 1, "encryptpurse <passphrase>",
      "Protects the keys of the purse with a passphrase." },
    { "unlock", RpcUnlock, 2, 2, "unlock <passphrase> <seconds>",
      "Unlocks the purse for a number of seconds; zero means until lock." },
    { "lock", RpcLock, 0, 0, "lock",
      "Locks the purse at once." },
    { "changepass", RpcChangePass, 2, 2, "changepass <old> <new>",
      "Changes the passphrase of the purse." },
    { "backuppurse", RpcBackupPurse, 1, 1, "backuppurse <path>",
      "Copies the purse file to another path." },

    { "setgenerate", RpcSetGenerate, 1, 2, "setgenerate <0|1> [threads]",
      "Turns background block generation off or on." },
    { "getgenerate", RpcGetGenerate, 0, 0, "getgenerate",
      "Prints 1 while background block generation is on, else 0." },
    { "generate", RpcGenerate, 1, 1, "generate <count>",
      "Generates blocks right now, paying a purse key, and prints their hashes." },
    { "getmininginfo", RpcGetMiningInfo, 0, 0, "getmininginfo",
      "Shows the state of block generation as key=value lines." }
};

const unsigned int COMMAND_COUNT = sizeof(COMMANDS) / sizeof(COMMANDS[0]);

}

const char* const RPC_METHOD_AUTH = "auth";
const char* const RPC_METHOD_QUIT = "quit";

const CRpcCommand* RpcFindCommand(const std::string& name)
{
    for (unsigned int i = 0; i < COMMAND_COUNT; ++i) {
        if (name == COMMANDS[i].m_name) {
            return &COMMANDS[i];
        }
    }
    return NULL;
}

unsigned int RpcCommandCount()
{
    return COMMAND_COUNT;
}

const CRpcCommand* RpcCommandAt(unsigned int index)
{
    if (index >= COMMAND_COUNT) {
        return NULL;
    }
    return &COMMANDS[index];
}

void RpcExecute(const CRpcRequest& request, CRpcResponse& response)
{
    response.Clear();
    const CRpcCommand* command = RpcFindCommand(request.m_method);
    if (command == NULL) {
        response.SetError(RPC_ERR_UNKNOWN_METHOD, "unknown method: " + request.m_method);
        return;
    }
    int count = (int)request.m_args.size();
    if (count < command->m_minArgs || count > command->m_maxArgs) {
        response.SetError(RPC_ERR_BAD_ARGUMENTS, std::string("usage: ") + command->m_usage);
        return;
    }
    command->m_handler(request, response);
}
// document version message parse
// relax chain reorg walk
// clean up block index lookup in the p2p layer
// relax RPC error codes
// guard coin selection loop on shutdown
