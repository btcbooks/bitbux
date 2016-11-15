#include "rpc_server.h"

#include <vector>

#include <pthread.h>

#include "core_chain_params.h"
#include "util_args.h"
#include "util_log.h"
#include "util_signal.h"
#include "util_sync.h"
#include "util_time.h"
#include "net_address.h"
#include "net_socket.h"
#include "net_thread_pool.h"
#include "rpc_acl.h"
#include "rpc_errors.h"
#include "rpc_line_reader.h"
#include "rpc_parser.h"
#include "rpc_response.h"
#include "rpc_table.h"

namespace {

const char* const DEFAULT_BIND = "127.0.0.1";
const long long MIN_PORT = 1;
const long long MAX_PORT = 65535;

// One accepted connection, owned by the worker that serves it.
class CRpcConnection {
public:
    CSocket m_socket;
    CService m_peer;
    std::string m_buffer;
    bool m_authorized;

    CRpcConnection(const CSocket& socket, const CService& peer);
};

CRpcConnection::CRpcConnection(const CSocket& socket, const CService& peer)
    : m_socket(socket), m_peer(peer), m_buffer(), m_authorized(false)
{
}

CCriticalSection g_rpcLock;
bool g_rpcRunning = false;
volatile bool g_rpcStop = false;
CSocket g_rpcListen;
uint16 g_rpcPort = 0;
pthread_t g_rpcAcceptThread;
CThreadPool g_rpcPool;
CRpcAcl g_rpcAcl;
std::string g_rpcPassword;

bool Fail(std::string* error, const std::string& text)
{
    if (error != NULL) {
        *error = text;
    }
    return LogError("rpc: %s", text.c_str());
}

bool Stopping()
{
    return g_rpcStop || ShutdownRequested();
}

bool SendResponse(CRpcConnection& conn, const CRpcResponse& response)
{
    std::string text = response.Serialize();
    return conn.m_socket.SendAll((const unsigned char*)text.c_str(), text.size(),
                                 RPC_SEND_TIMEOUT_MS);
}

bool SendFailure(CRpcConnection& conn, int code, const std::string& message)
{
    CRpcResponse response;
    response.SetError(code, message);
    return SendResponse(conn, response);
}

// Waits for the next request line. Returns an RPC_READ_ code other than
// RPC_READ_TIMEOUT; an idle connection and a stopping server both count
// as closed.
int WaitForRequest(CRpcConnection& conn, std::string& line)
{
    int waited = 0;
    while (!Stopping()) {
        int result = RpcReadLine(conn.m_socket, conn.m_buffer, line, RPC_ACCEPT_POLL_MS,
                                 RPC_MAX_LINE_LENGTH);
        if (result != RPC_READ_TIMEOUT) {
            return result;
        }
        waited += RPC_ACCEPT_POLL_MS;
        if (waited >= RPC_IDLE_TIMEOUT_MS) {
            LogDebug("rpc", "closing idle connection from %s", conn.m_peer.ToStringIp().c_str());
            return RPC_READ_CLOSED;
        }
    }
    return RPC_READ_CLOSED;
}

// Answers an "auth" request. Returns false when the connection must be
// closed.
bool HandleAuth(CRpcConnection& conn, const CRpcRequest& request)
{
    if (request.m_args.size() != 1) {
        SendFailure(conn, RPC_ERR_BAD_ARGUMENTS, "usage: auth <password>");
        return g_rpcPassword.empty() || conn.m_authorized;
    }
    if (g_rpcPassword.empty() || RpcPasswordMatches(g_rpcPassword, request.m_args[0])) {
        conn.m_authorized = true;
        CRpcResponse response;
        return SendResponse(conn, response);
    }
    LogPrintf("rpc: wrong password from %s", conn.m_peer.ToStringIp().c_str());
    // Slow down password guessing before the connection is dropped.
    SleepMillis(RPC_AUTH_FAIL_DELAY_MS);
    SendFailure(conn, RPC_ERR_AUTH, "wrong password");
    return false;
}

// Handles one request line. Returns false when the connection must be
// closed afterwards.
bool HandleLine(CRpcConnection& conn, const std::string& line)
{
    CRpcRequest request;
    std::string parseError;
    if (!RpcParseLine(line, request, &parseError)) {
        return SendFailure(conn, RPC_ERR_BAD_ARGUMENTS, parseError);
    }

    if (request.m_method == RPC_METHOD_QUIT) {
        CRpcResponse response;
        SendResponse(conn, response);
        return false;
    }
    if (request.m_method == RPC_METHOD_AUTH) {
        return HandleAuth(conn, request);
    }
    if (!g_rpcPassword.empty() && !conn.m_authorized) {
        SendFailure(conn, RPC_ERR_AUTH, "authentication required: send auth <password> first");
        return false;
    }
    if (ShutdownRequested()) {
        SendFailure(conn, RPC_ERR_SHUTTING_DOWN, "the node is shutting down");
        return false;
    }

    // Only the method name goes to the journal: arguments may be secrets.
    LogDebug("rpc", "request %s from %s", request.m_method.c_str(),
             conn.m_peer.ToStringIp().c_str());
    CRpcResponse response;
    RpcExecute(request, response);
    return SendResponse(conn, response);
}

void ServeConnection(void* arg)
{
    CRpcConnection* conn = (CRpcConnection*)arg;
    bool open = true;
    while (open) {
        std::string line;
        int result = WaitForRequest(*conn, line);
        if (result == RPC_READ_TOO_LONG) {
            SendFailure(*conn, RPC_ERR_BAD_ARGUMENTS, "request line too long");
            open = false;
        } else if (result != RPC_READ_LINE) {
            open = false;
        } else {
            open = HandleLine(*conn, line);
        }
    }
    conn->m_socket.Close();
    delete conn;
}

void* AcceptLoop(void* arg)
{
    (void)arg;
    while (!Stopping()) {
        int ready = g_rpcListen.WaitReadable(RPC_ACCEPT_POLL_MS);
        if (ready < 0) {
            SleepMillis(RPC_ACCEPT_POLL_MS);
            continue;
        }
        if (ready == 0) {
            continue;
        }
        CSocket client;
        CService peer;
        if (!g_rpcListen.Accept(client, peer)) {
            continue;
        }

        CRpcConnection* conn = new CRpcConnection(client, peer);
        if (!g_rpcAcl.Allows(peer)) {
            LogPrintf("rpc: refused connection from %s", peer.ToStringIp().c_str());
            SendFailure(*conn, RPC_ERR_ADDRESS_DENIED, "address not allowed");
            conn->m_socket.Close();
            delete conn;
            continue;
        }
        if (!g_rpcPool.Submit(ServeConnection, conn)) {
            LogError("rpc: too many waiting connections, dropping %s", peer.ToStringIp().c_str());
            SendFailure(*conn, RPC_ERR_INTERNAL, "too many connections");
            conn->m_socket.Close();
            delete conn;
        }
    }
    return NULL;
}

}

bool RpcPasswordMatches(const std::string& expected, const std::string& supplied)
{
    // Every byte of the supplied text is compared, with the expected text
    // repeated as needed, so the running time does not reveal how long a
    // matching prefix is.
    unsigned int difference = (unsigned int)(expected.size() ^ supplied.size());
    if (expected.empty()) {
        return supplied.empty();
    }
    for (size_t i = 0; i < supplied.size(); ++i) {
        unsigned char a = (unsigned char)expected[i % expected.size()];
        unsigned char b = (unsigned char)supplied[i];
        difference |= (unsigned int)(a ^ b);
    }
    return difference == 0;
}

bool RpcStart(std::string* error)
{
    CScopedLock lock(g_rpcLock);
    if (g_rpcRunning) {
        return Fail(error, "the command interface is already running");
    }

    long long port = GetIntArg("rpcport", (long long)Params().m_rpcPort);
    if (port < MIN_PORT || port > MAX_PORT) {
        return Fail(error, StrFormat("rpcport %lld is not a valid port", port));
    }
    std::string bindText = GetArg("rpcbind", DEFAULT_BIND);
    CService bindAddr;
    if (!bindAddr.SetString(bindText, (uint16)port)) {
        return Fail(error, "rpcbind is not a valid address: " + bindText);
    }
    // An explicit port inside rpcbind does not override rpcport.
    bindAddr.m_port = (uint16)port;

    std::string aclError;
    if (!RpcBuildAcl(GetMultiArg("rpcallowip"), g_rpcAcl, &aclError)) {
        return Fail(error, aclError);
    }
    g_rpcPassword = GetArg("rpcpassword", "");
    if (g_rpcPassword.empty() && !bindAddr.IsLoopback()) {
        return Fail(error, "rpcpassword must be set when rpcbind is not a loopback address");
    }

    CSocket listener;
    if (!listener.Listen(bindAddr)) {
        return Fail(error, "cannot listen on " + bindAddr.ToString() + ": " +
                           CSocket::LastError());
    }
    if (!g_rpcPool.Start(RPC_WORKER_THREADS)) {
        listener.Close();
        return Fail(error, "cannot start the command worker threads");
    }

    g_rpcListen = listener;
    g_rpcPort = (uint16)port;
    g_rpcStop = false;
    if (!ThreadStart(AcceptLoop, NULL, &g_rpcAcceptThread)) {
        g_rpcStop = true;
        g_rpcPool.Stop();
        g_rpcListen.Close();
        g_rpcPort = 0;
        return Fail(error, "cannot start the command accepting thread");
    }

    g_rpcRunning = true;
    LogPrintf("rpc: command interface listening on %s, %u address patterns, password %s",
              bindAddr.ToString().c_str(), g_rpcAcl.Size(),
              g_rpcPassword.empty() ? "not required" : "required");
    return true;
}

void RpcStop()
{
    CScopedLock lock(g_rpcLock);
    if (!g_rpcRunning) {
        return;
    }
    g_rpcStop = true;
    ThreadJoin(g_rpcAcceptThread);
    g_rpcListen.Close();
    // The workers notice the stop flag within one poll interval.
    g_rpcPool.Stop();
    g_rpcPassword.clear();
    g_rpcAcl.Clear();
    g_rpcPort = 0;
    g_rpcRunning = false;
    LogPrintf("rpc: command interface stopped");
}

bool RpcRunning()
{
    CScopedLock lock(g_rpcLock);
    return g_rpcRunning;
}

uint16 RpcListenPort()
{
    CScopedLock lock(g_rpcLock);
    return g_rpcPort;
}
// simplify compact block fill in the p2p layer
// refactor tx relay filter on shutdown
// guard shutdown sequence during reindex
// simplify signal handlers
// consolidate compact block fill
// tidy Base58Check round trip
