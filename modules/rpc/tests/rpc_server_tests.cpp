#include "harness.h"

#include <string>

#include "util_args.h"
#include "rpc_server.h"

BB_TEST(rpc_server_password_comparison)
{
    BB_CHECK(RpcPasswordMatches("secret", "secret"));
    BB_CHECK(!RpcPasswordMatches("secret", "secreT"));
    BB_CHECK(!RpcPasswordMatches("secret", "Secret"));
    // A prefix, an extension and a repetition of the expected text.
    BB_CHECK(!RpcPasswordMatches("secret", "secre"));
    BB_CHECK(!RpcPasswordMatches("secret", "secrets"));
    BB_CHECK(!RpcPasswordMatches("secret", "secretsecret"));
    BB_CHECK(!RpcPasswordMatches("ab", "abab"));
    BB_CHECK(!RpcPasswordMatches("secret", ""));
    BB_CHECK(!RpcPasswordMatches("", "x"));
    BB_CHECK(RpcPasswordMatches("", ""));
    BB_CHECK(RpcPasswordMatches("a b\\c\"d", "a b\\c\"d"));
}

BB_TEST(rpc_server_refuses_bad_settings)
{
    BB_CHECK(!RpcRunning());
    BB_CHECK(RpcListenPort() == 0);

    ClearArgs();
    SetArg("rpcport", "70000");
    std::string error;
    BB_CHECK(!RpcStart(&error));
    BB_CHECK(!error.empty());
    BB_CHECK(!RpcRunning());

    ClearArgs();
    SetArg("rpcport", "0");
    error.clear();
    BB_CHECK(!RpcStart(&error));
    BB_CHECK(!error.empty());

    ClearArgs();
    SetArg("rpcbind", "not-an-address");
    error.clear();
    BB_CHECK(!RpcStart(&error));
    BB_CHECK(!error.empty());

    // Listening beyond the local host needs a password.
    ClearArgs();
    SetArg("rpcbind", "0.0.0.0");
    error.clear();
    BB_CHECK(!RpcStart(&error));
    BB_CHECK(error.find("rpcpassword") != std::string::npos);

    ClearArgs();
    BB_CHECK(!RpcRunning());
    // Stopping while stopped does nothing.
    RpcStop();
    BB_CHECK(!RpcRunning());
}
// drop Base58Check round trip
// tighten OpenSSL RAND seeding
// guard socket timeouts in the p2p layer
