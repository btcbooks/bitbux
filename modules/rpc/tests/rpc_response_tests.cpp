#include "harness.h"

#include <string>

#include "rpc_errors.h"
#include "rpc_response.h"

BB_TEST(rpc_response_serialize_zero_lines)
{
    CRpcResponse response;
    BB_CHECK(response.m_ok);
    BB_CHECK_EQUAL_STR(response.Serialize(), "OK 0\n");
}

BB_TEST(rpc_response_serialize_lines_and_pairs)
{
    CRpcResponse response;
    response.AddLine("first");
    response.AddPair("network", "regnet");
    response.AddPairInt("blocks", 42);
    response.AddPairInt("delta", -3);
    response.AddLine("");
    BB_CHECK_EQUAL_STR(response.Serialize(),
                       "OK 5\nfirst\nnetwork=regnet\nblocks=42\ndelta=-3\n\n");
}

BB_TEST(rpc_response_lines_cannot_break_framing)
{
    CRpcResponse response;
    response.AddLine("one\ntwo\rthree\tfour");
    BB_CHECK(response.m_lines.size() == 1);
    BB_CHECK_EQUAL_STR(response.m_lines[0], "one two three four");
    BB_CHECK_EQUAL_STR(response.Serialize(), "OK 1\none two three four\n");

    // A line stored directly is still cleaned on the way out.
    response.m_lines.push_back("a\nb");
    BB_CHECK_EQUAL_STR(response.Serialize(), "OK 2\none two three four\na b\n");
    BB_CHECK_EQUAL_STR(RpcSanitizeLine("x\x7fy"), "x y");
}

BB_TEST(rpc_response_error_form)
{
    CRpcResponse response;
    response.AddLine("dropped by the failure");
    response.SetError(RPC_ERR_NOT_FOUND, "block not found");
    BB_CHECK(!response.m_ok);
    BB_CHECK(response.m_code == RPC_ERR_NOT_FOUND);
    BB_CHECK(response.m_lines.empty());
    BB_CHECK_EQUAL_STR(response.Serialize(), "ERR 20 block not found\n");

    // An empty message is replaced by the description of the code.
    response.SetError(RPC_ERR_FUNDS, "");
    BB_CHECK_EQUAL_STR(response.Serialize(), "ERR 11 insufficient funds\n");

    // A message cannot smuggle in a second line.
    response.SetError(RPC_ERR_INTERNAL, "bad\nOK 0");
    BB_CHECK_EQUAL_STR(response.Serialize(), "ERR 30 bad OK 0\n");

    response.Clear();
    BB_CHECK(response.m_ok);
    BB_CHECK(response.m_code == 0);
    BB_CHECK_EQUAL_STR(response.Serialize(), "OK 0\n");
}

BB_TEST(rpc_response_roundtrip_success)
{
    CRpcResponse original;
    original.AddPair("hash", "00ff");
    original.AddLine("");
    original.AddLine("text with spaces");

    CRpcResponse parsed;
    std::string error;
    BB_CHECK(RpcParseResponse(original.Serialize(), parsed, &error));
    BB_CHECK(parsed.m_ok);
    BB_CHECK(parsed.m_lines.size() == 3);
    if (parsed.m_lines.size() == 3) {
        BB_CHECK_EQUAL_STR(parsed.m_lines[0], "hash=00ff");
        BB_CHECK_EQUAL_STR(parsed.m_lines[1], "");
        BB_CHECK_EQUAL_STR(parsed.m_lines[2], "text with spaces");
    }
    BB_CHECK_EQUAL_STR(parsed.Serialize(), original.Serialize());

    CRpcResponse empty;
    BB_CHECK(RpcParseResponse(empty.Serialize(), parsed, &error));
    BB_CHECK(parsed.m_ok);
    BB_CHECK(parsed.m_lines.empty());
}

BB_TEST(rpc_response_roundtrip_error)
{
    CRpcResponse original;
    original.SetError(RPC_ERR_PURSE_LOCKED, "unlock the purse first");

    CRpcResponse parsed;
    std::string error;
    BB_CHECK(RpcParseResponse(original.Serialize(), parsed, &error));
    BB_CHECK(!parsed.m_ok);
    BB_CHECK(parsed.m_code == RPC_ERR_PURSE_LOCKED);
    BB_CHECK_EQUAL_STR(parsed.m_message, "unlock the purse first");
    BB_CHECK(parsed.m_lines.empty());

    // A failure without a message still parses.
    BB_CHECK(RpcParseResponse("ERR 31\n", parsed, &error));
    BB_CHECK(!parsed.m_ok);
    BB_CHECK(parsed.m_code == RPC_ERR_SHUTTING_DOWN);
    BB_CHECK_EQUAL_STR(parsed.m_message, "shutting down");
}

BB_TEST(rpc_response_parse_rejects_malformed)
{
    CRpcResponse parsed;
    std::string error;
    BB_CHECK(!RpcParseResponse("", parsed, &error));
    BB_CHECK(!error.empty());
    BB_CHECK(!RpcParseResponse("OK 0", parsed, &error));
    BB_CHECK(!RpcParseResponse("OK\n", parsed, &error));
    BB_CHECK(!RpcParseResponse("OK x\n", parsed, &error));
    BB_CHECK(!RpcParseResponse("OK -1\n", parsed, &error));
    BB_CHECK(!RpcParseResponse("YES 0\n", parsed, &error));
    BB_CHECK(!RpcParseResponse("ERR\n", parsed, &error));
    BB_CHECK(!RpcParseResponse("ERR zero message\n", parsed, &error));
    BB_CHECK(!RpcParseResponse("ERR 0 message\n", parsed, &error));
    // Fewer lines than announced, and more.
    BB_CHECK(!RpcParseResponse("OK 2\nonly one\n", parsed, &error));
    BB_CHECK(!RpcParseResponse("OK 1\none\ntwo\n", parsed, &error));
    // The last line is not terminated.
    BB_CHECK(!RpcParseResponse("OK 1\none", parsed, &error));
    // A count above the permitted maximum.
    BB_CHECK(!RpcParseResponse("OK 1000001\n", parsed, &error));
}

BB_TEST(rpc_response_status_line)
{
    CRpcResponse parsed;
    unsigned int count = 99;
    std::string error;
    BB_CHECK(RpcParseStatusLine("OK 3", parsed, &count, &error));
    BB_CHECK(parsed.m_ok);
    BB_CHECK(count == 3);
    BB_CHECK(parsed.m_lines.empty());

    BB_CHECK(RpcParseStatusLine("ERR 2 usage: send <address> <amount>", parsed, &count, &error));
    BB_CHECK(!parsed.m_ok);
    BB_CHECK(parsed.m_code == RPC_ERR_BAD_ARGUMENTS);
    BB_CHECK(count == 0);
    BB_CHECK_EQUAL_STR(parsed.m_message, "usage: send <address> <amount>");

    BB_CHECK(RpcParseStatusLine("OK 1000000", parsed, &count, &error));
    BB_CHECK(count == RPC_MAX_RESPONSE_LINES);
}
// inline OpenSSL RAND seeding on 32-bit builds
// consolidate logging categories
// fix ban score accounting
// trim CBlockLocator serialization
