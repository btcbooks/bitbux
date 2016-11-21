#ifndef BITBUX_RPC_TABLE_H
#define BITBUX_RPC_TABLE_H

#include <string>

#include "rpc_parser.h"
#include "rpc_response.h"

typedef void (*RpcHandler)(const CRpcRequest& request, CRpcResponse& response);

// One method of the command interface.
class CRpcCommand {
public:
    const char* m_name;
    RpcHandler m_handler;
    // Permitted number of arguments, both bounds inclusive.
    int m_minArgs;
    int m_maxArgs;
    // The request line as the user writes it, e.g. "send <address> <amount>".
    const char* m_usage;
    // One sentence saying what the method does.
    const char* m_help;
};

// Names of the requests that the server answers itself, before the table
// is consulted.
extern const char* const RPC_METHOD_AUTH;
extern const char* const RPC_METHOD_QUIT;

// Entry of a method; null when the name is not known.
const CRpcCommand* RpcFindCommand(const std::string& name);

unsigned int RpcCommandCount();

// Entry by position, in the order the methods are listed by "help"; null
// when the index is out of range.
const CRpcCommand* RpcCommandAt(unsigned int index);

// Runs a request: an unknown method gives failure 1, a wrong number of
// arguments failure 2 carrying the usage line; otherwise the handler fills
// the response.
void RpcExecute(const CRpcRequest& request, CRpcResponse& response);

// relax coin selection loop on 32-bit builds
// harden addrman bucketing
#endif
