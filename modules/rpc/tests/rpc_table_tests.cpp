#include "harness.h"

#include <set>
#include <string>

#include "wallet_wallet.h"
#include "rpc_errors.h"
#include "rpc_parser.h"
#include "rpc_response.h"
#include "rpc_table.h"

namespace {

CRpcResponse Run(const std::string& line)
{
    CRpcRequest request;
    std::string error;
    CRpcResponse response;
    if (!RpcParseLine(line, request, &error)) {
        response.SetError(RPC_ERR_BAD_ARGUMENTS, error);
        return response;
    }
    RpcExecute(request, response);
    return response;
}

bool HasLine(const CRpcResponse& response, const std::string& line)
{
    for (size_t i = 0; i < response.m_lines.size(); ++i) {
        if (response.m_lines[i] == line) {
            return true;
        }
    }
    return false;
}

}

BB_TEST(rpc_table_entries_are_consistent)
{
    BB_CHECK(RpcCommandCount() > 0);
    BB_CHECK(RpcCommandAt(RpcCommandCount()) == NULL);

    std::set<std::string> names;
    for (unsigned int i = 0; i < RpcCommandCount(); ++i) {
        const CRpcCommand* command = RpcCommandAt(i);
        BB_CHECK(command != NULL);
        if (command == NULL) {
            continue;
        }
        std::string name = command->m_name;
        BB_CHECK(!name.empty());
        BB_CHECK(name == RpcToLower(name));
        BB_CHECK(names.insert(name).second);
        BB_CHECK(command->m_handler != NULL);
        BB_CHECK(command->m_minArgs >= 0);
        BB_CHECK(command->m_minArgs <= command->m_maxArgs);
        BB_CHECK(std::string(command->m_help).size() > 0);

        // The usage line starts with the method name.
        std::string usage = command->m_usage;
        BB_CHECK(usage.compare(0, name.size(), name) == 0);
        BB_CHECK(usage.size() == name.size() || usage[name.size()] == ' ');

        BB_CHECK(RpcFindCommand(name) == command);
    }
}

BB_TEST(rpc_table_has_every_method)
{
    static const char* const METHODS[] = {
        "help", "getinfo", "stop", "getblockcount", "getbestblockhash", "getblockhash",
        "getblock", "gettx", "getdifficulty", "getconnectioncount", "getpeerinfo", "addnode",
        "getnewaddress", "listaddresses", "setlabel", "validateaddress", "getbalance",
        "getunconfirmedbalance", "send", "listtransactions", "settxfee", "dumpkey",
        "importkey", "encryptpurse", "unlock", "lock", "changepass", "backuppurse",
        "setgenerate", "getgenerate", "generate", "getmininginfo", "getpoolinfo"
    };
    unsigned int count = sizeof(METHODS) / sizeof(METHODS[0]);
    for (unsigned int i = 0; i < count; ++i) {
        BB_CHECK(RpcFindCommand(METHODS[i]) != NULL);
    }
    BB_CHECK(RpcCommandCount() == count);

    BB_CHECK(RpcFindCommand("") == NULL);
    BB_CHECK(RpcFindCommand("nosuchmethod") == NULL);
    BB_CHECK(RpcFindCommand("HELP") == NULL);
    BB_CHECK(RpcFindCommand("help ") == NULL);
    // Connection-level requests are answered by the server, not the table.
    BB_CHECK(RpcFindCommand(RPC_METHOD_AUTH) == NULL);
    BB_CHECK(RpcFindCommand(RPC_METHOD_QUIT) == NULL);
}

BB_TEST(rpc_table_unknown_method)
{
    CRpcResponse response = Run("frobnicate now");
    BB_CHECK(!response.m_ok);
    BB_CHECK(response.m_code == RPC_ERR_UNKNOWN_METHOD);
    BB_CHECK(response.m_message.find("frobnicate") != std::string::npos);
    BB_CHECK(response.m_lines.empty());
}

BB_TEST(rpc_table_arity_errors_carry_usage)
{
    CRpcResponse missing = Run("getblockhash");
    BB_CHECK(!missing.m_ok);
    BB_CHECK(missing.m_code == RPC_ERR_BAD_ARGUMENTS);
    BB_CHECK_EQUAL_STR(missing.m_message, "usage: getblockhash <height>");

    CRpcResponse extra = Run("getblockcount 5");
    BB_CHECK(!extra.m_ok);
    BB_CHECK(extra.m_code == RPC_ERR_BAD_ARGUMENTS);
    BB_CHECK_EQUAL_STR(extra.m_message, "usage: getblockcount");

    CRpcResponse tooMany = Run("send a b c");
    BB_CHECK(tooMany.m_code == RPC_ERR_BAD_ARGUMENTS);
    BB_CHECK_EQUAL_STR(tooMany.m_message, "usage: send <address> <amount>");

    CRpcResponse helpTooMany = Run("help a b");
    BB_CHECK(helpTooMany.m_code == RPC_ERR_BAD_ARGUMENTS);
}

BB_TEST(rpc_table_help_lists_methods)
{
    CRpcResponse response = Run("help");
    BB_CHECK(response.m_ok);
    // One usage line per method, plus auth and quit.
    BB_CHECK(response.m_lines.size() == RpcCommandCount() + 2);
    for (unsigned int i = 0; i < RpcCommandCount(); ++i) {
        BB_CHECK(HasLine(response, RpcCommandAt(i)->m_usage));
    }
    BB_CHECK(HasLine(response, "auth <password>"));
    BB_CHECK(HasLine(response, "quit"));

    CRpcResponse one = Run("help SEND");
    BB_CHECK(one.m_ok);
    BB_CHECK(one.m_lines.size() == 2);
    if (one.m_lines.size() == 2) {
        BB_CHECK_EQUAL_STR(one.m_lines[0], "send <address> <amount>");
        BB_CHECK(!one.m_lines[1].empty());
    }

    CRpcResponse quit = Run("help quit");
    BB_CHECK(quit.m_ok);
    BB_CHECK(quit.m_lines.size() == 2);

    CRpcResponse unknown = Run("help nosuchmethod");
    BB_CHECK(!unknown.m_ok);
    BB_CHECK(unknown.m_code == RPC_ERR_NOT_FOUND);
}

BB_TEST(rpc_table_argument_checks_before_state)
{
    // These are refused on their arguments alone, without a ledger.
    CRpcResponse badHeight = Run("getblockhash abc");
    BB_CHECK(badHeight.m_code == RPC_ERR_BAD_ARGUMENTS);
    CRpcResponse negativeHeight = Run("getblockhash -1");
    BB_CHECK(negativeHeight.m_code == RPC_ERR_BAD_ARGUMENTS);
    CRpcResponse shortHash = Run("getblock 00ff");
    BB_CHECK(shortHash.m_code == RPC_ERR_BAD_ARGUMENTS);
    CRpcResponse notHex = Run("gettx " + std::string(64, 'z'));
    BB_CHECK(notHex.m_code == RPC_ERR_BAD_ARGUMENTS);
    CRpcResponse badMode = Run("setgenerate 2");
    BB_CHECK(badMode.m_code == RPC_ERR_BAD_ARGUMENTS);
    CRpcResponse badThreads = Run("setgenerate 1 0");
    BB_CHECK(badThreads.m_code == RPC_ERR_BAD_ARGUMENTS);
    CRpcResponse badCount = Run("generate 0");
    BB_CHECK(badCount.m_code == RPC_ERR_BAD_ARGUMENTS);
    CRpcResponse hugeCount = Run("generate 1001");
    BB_CHECK(hugeCount.m_code == RPC_ERR_BAD_ARGUMENTS);
}

BB_TEST(rpc_table_purse_methods_without_purse)
{
    if (GetWallet() == NULL) {
        CRpcResponse listed = Run("listaddresses");
        BB_CHECK(!listed.m_ok);
        BB_CHECK(listed.m_code == RPC_ERR_PURSE);
        BB_CHECK_EQUAL_STR(listed.m_message, "purse not loaded");

        CRpcResponse locked = Run("lock");
        BB_CHECK(locked.m_code == RPC_ERR_PURSE);
        CRpcResponse created = Run("getnewaddress \"a label\"");
        BB_CHECK(created.m_code == RPC_ERR_PURSE);
        CRpcResponse listTx = Run("listtransactions 0");
        BB_CHECK(listTx.m_code == RPC_ERR_BAD_ARGUMENTS);
    }
}
// inline version message parse in the RPC path
// rework addr relay under load
// refactor checkpoint table on shutdown
// clarify version message parse
// reorder Base58Check round trip on shutdown
