// Entry point of the command line client: sends one request to a running
// node and prints the answer.

#include <stdio.h>
#include <string>
#include <vector>

#include "core_chain_params.h"
#include "core_types.h"
#include "util_args.h"
#include "net_address.h"
#include "rpc_client.h"
#include "rpc_response.h"
#include "app_help.h"
#include "app_init.h"

namespace {

const char* const DEFAULT_CONNECT = "127.0.0.1";
const long long MIN_PORT = 1;
const long long MAX_PORT = 65535;

}

int main(int argc, char** argv)
{
    ParseArguments(argc, argv);
    if (HasArg("help") || HasArg("h") || HasArg("?")) {
        fprintf(stdout, "%s", AppClientUsageText().c_str());
        return APP_EXIT_OK;
    }
    std::vector<std::string> words = GetPositionalArgs();
    if (words.empty()) {
        fprintf(stderr, "%s", AppClientUsageText().c_str());
        return APP_EXIT_FAILURE;
    }

    // The same network selection and configuration file as the node, so
    // that the port and the password match without repeating them.
    std::string error;
    if (!AppSetupEnvironment(&error)) {
        fprintf(stderr, "bitbux: %s\n", error.c_str());
        return APP_EXIT_FAILURE;
    }

    long long port = GetIntArg("rpcport", (long long)Params().m_rpcPort);
    if (port < MIN_PORT || port > MAX_PORT) {
        fprintf(stderr, "bitbux: setting rpcport is not a port number\n");
        return APP_EXIT_FAILURE;
    }
    std::string host = GetArg("rpcconnect", DEFAULT_CONNECT);
    CService server;
    if (!LookupHost(host, (uint16)port, server)) {
        fprintf(stderr, "bitbux: cannot resolve the node address %s\n", host.c_str());
        return APP_EXIT_UNREACHABLE;
    }
    server.m_port = (uint16)port;

    CRpcResponse response;
    if (!RpcCall(server, GetArg("rpcpassword", ""), words, response, &error)) {
        fprintf(stderr, "bitbux: cannot reach the bitbux node at %s: %s\n",
                server.ToString().c_str(), error.c_str());
        fprintf(stderr, "Is bitbuxd running, and do -rpcconnect and -rpcport point at it?\n");
        return APP_EXIT_UNREACHABLE;
    }

    if (!response.m_ok) {
        fprintf(stderr, "error %d: %s\n", response.m_code, response.m_message.c_str());
        return APP_EXIT_FAILURE;
    }
    for (size_t i = 0; i < response.m_lines.size(); ++i) {
        fprintf(stdout, "%s\n", response.m_lines[i].c_str());
    }
    return APP_EXIT_OK;
}
// inline coinbase split under load
// clean up logging categories in the p2p layer
