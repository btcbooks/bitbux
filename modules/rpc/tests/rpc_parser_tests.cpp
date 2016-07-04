#include "harness.h"

#include <string>
#include <vector>

#include "rpc_parser.h"

namespace {

bool Parses(const std::string& line, CRpcRequest& request)
{
    std::string error;
    return RpcParseLine(line, request, &error);
}

// True when the line is refused and a reason is given.
bool Refused(const std::string& line)
{
    CRpcRequest request;
    std::string error;
    if (RpcParseLine(line, request, &error)) {
        return false;
    }
    return !error.empty() && request.m_method.empty() && request.m_args.empty();
}

}

BB_TEST(rpc_parser_plain_words)
{
    CRpcRequest request;
    BB_CHECK(Parses("getinfo", request));
    BB_CHECK_EQUAL_STR(request.m_method, "getinfo");
    BB_CHECK(request.m_args.empty());

    BB_CHECK(Parses("send Babc 1.5", request));
    BB_CHECK_EQUAL_STR(request.m_method, "send");
    BB_CHECK(request.m_args.size() == 2);
    if (request.m_args.size() == 2) {
        BB_CHECK_EQUAL_STR(request.m_args[0], "Babc");
        BB_CHECK_EQUAL_STR(request.m_args[1], "1.5");
    }
}

BB_TEST(rpc_parser_terminators_and_spacing)
{
    CRpcRequest request;
    BB_CHECK(Parses("getblockcount\n", request));
    BB_CHECK_EQUAL_STR(request.m_method, "getblockcount");
    BB_CHECK(Parses("getblockcount\r\n", request));
    BB_CHECK_EQUAL_STR(request.m_method, "getblockcount");
    BB_CHECK(request.m_args.empty());

    // Runs of spaces and tabs separate words; leading and trailing ones
    // are ignored.
    BB_CHECK(Parses("  \t setlabel \t  addr   name  \r\n", request));
    BB_CHECK_EQUAL_STR(request.m_method, "setlabel");
    BB_CHECK(request.m_args.size() == 2);
    if (request.m_args.size() == 2) {
        BB_CHECK_EQUAL_STR(request.m_args[0], "addr");
        BB_CHECK_EQUAL_STR(request.m_args[1], "name");
    }
}

BB_TEST(rpc_parser_method_is_lower_cased)
{
    CRpcRequest request;
    BB_CHECK(Parses("GetInfo ARG", request));
    BB_CHECK_EQUAL_STR(request.m_method, "getinfo");
    BB_CHECK(request.m_args.size() == 1);
    if (request.m_args.size() == 1) {
        BB_CHECK_EQUAL_STR(request.m_args[0], "ARG");
    }
}

BB_TEST(rpc_parser_quoted_words)
{
    CRpcRequest request;
    BB_CHECK(Parses("setlabel addr \"my savings\"", request));
    BB_CHECK(request.m_args.size() == 2);
    if (request.m_args.size() == 2) {
        BB_CHECK_EQUAL_STR(request.m_args[1], "my savings");
    }

    // An empty quoted word is an argument of its own.
    BB_CHECK(Parses("setlabel addr \"\"", request));
    BB_CHECK(request.m_args.size() == 2);
    if (request.m_args.size() == 2) {
        BB_CHECK_EQUAL_STR(request.m_args[1], "");
    }

    BB_CHECK(Parses("unlock \"a \\\"quoted\\\" pass\\\\word\" 60", request));
    BB_CHECK(request.m_args.size() == 2);
    if (request.m_args.size() == 2) {
        BB_CHECK_EQUAL_STR(request.m_args[0], "a \"quoted\" pass\\word");
        BB_CHECK_EQUAL_STR(request.m_args[1], "60");
    }

    // A backslash outside quotes is an ordinary character.
    BB_CHECK(Parses("backuppurse C:\\copy", request));
    BB_CHECK(request.m_args.size() == 1);
    if (request.m_args.size() == 1) {
        BB_CHECK_EQUAL_STR(request.m_args[0], "C:\\copy");
    }

    // The method itself may be quoted.
    BB_CHECK(Parses("\"help\" \"send\"", request));
    BB_CHECK_EQUAL_STR(request.m_method, "help");
}

BB_TEST(rpc_parser_rejects_malformed_lines)
{
    BB_CHECK(Refused(""));
    BB_CHECK(Refused("\n"));
    BB_CHECK(Refused("\r\n"));
    BB_CHECK(Refused("   \t "));
    BB_CHECK(Refused("setlabel addr \"unterminated"));
    BB_CHECK(Refused("setlabel addr \"ends with escape\\"));
    BB_CHECK(Refused("setlabel addr \"bad \\n escape\""));
    BB_CHECK(Refused("setlabel addr \"glued\"tail"));
    BB_CHECK(Refused("setlabel ad\"dr label"));
    BB_CHECK(Refused("\"\" argument"));
    BB_CHECK(Refused(std::string("get\x01info")));
    BB_CHECK(Refused(std::string("setlabel addr \"a\x7f\"")));
    // A line break in the middle is a control character, not a terminator.
    BB_CHECK(Refused("getinfo\nstop\n"));
}

BB_TEST(rpc_parser_line_length_limit)
{
    // Exactly at the limit: accepted, with or without the terminator.
    std::string longest = "help " + std::string(RPC_MAX_LINE_LENGTH - 5, 'x');
    BB_CHECK(longest.size() == RPC_MAX_LINE_LENGTH);
    CRpcRequest request;
    BB_CHECK(Parses(longest, request));
    BB_CHECK(request.m_args.size() == 1);
    BB_CHECK(Parses(longest + "\r\n", request));

    // One byte more: refused.
    BB_CHECK(Refused(longest + "x"));
    BB_CHECK(Refused(longest + "x\n"));
}

BB_TEST(rpc_parser_quote_argument)
{
    BB_CHECK_EQUAL_STR(RpcQuoteArgument("plain"), "plain");
    BB_CHECK_EQUAL_STR(RpcQuoteArgument(""), "\"\"");
    BB_CHECK_EQUAL_STR(RpcQuoteArgument("two words"), "\"two words\"");
    BB_CHECK_EQUAL_STR(RpcQuoteArgument("say \"hi\""), "\"say \\\"hi\\\"\"");
    BB_CHECK_EQUAL_STR(RpcQuoteArgument("back\\slash"), "\"back\\\\slash\"");
}

BB_TEST(rpc_parser_format_roundtrip)
{
    std::vector<std::string> words;
    words.push_back("changepass");
    words.push_back("old pass \"1\"");
    words.push_back("");
    words.push_back("trailing\\");
    words.push_back("simple");

    std::string line = RpcFormatRequest(words);
    CRpcRequest request;
    BB_CHECK(Parses(line + "\n", request));
    BB_CHECK_EQUAL_STR(request.m_method, "changepass");
    BB_CHECK(request.m_args.size() == 4);
    if (request.m_args.size() == 4) {
        BB_CHECK_EQUAL_STR(request.m_args[0], words[1]);
        BB_CHECK_EQUAL_STR(request.m_args[1], words[2]);
        BB_CHECK_EQUAL_STR(request.m_args[2], words[3]);
        BB_CHECK_EQUAL_STR(request.m_args[3], words[4]);
    }

    std::vector<std::string> none;
    BB_CHECK_EQUAL_STR(RpcFormatRequest(none), "");
}

BB_TEST(rpc_parser_integers)
{
    long long value = -1;
    BB_CHECK(RpcParseInt("0", &value));
    BB_CHECK(value == 0);
    BB_CHECK(RpcParseInt("1000", &value));
    BB_CHECK(value == 1000);
    BB_CHECK(RpcParseInt("-17", &value));
    BB_CHECK(value == -17);
    BB_CHECK(RpcParseInt("007", &value));
    BB_CHECK(value == 7);
    BB_CHECK(RpcParseInt("999999999999999999", &value));
    BB_CHECK(value == 999999999999999999LL);

    BB_CHECK(!RpcParseInt("", &value));
    BB_CHECK(!RpcParseInt("-", &value));
    BB_CHECK(!RpcParseInt("+5", &value));
    BB_CHECK(!RpcParseInt("12a", &value));
    BB_CHECK(!RpcParseInt(" 12", &value));
    BB_CHECK(!RpcParseInt("1.5", &value));
    // Nineteen digits are refused before they could overflow.
    BB_CHECK(!RpcParseInt("1000000000000000000", &value));
}

BB_TEST(rpc_parser_to_lower)
{
    BB_CHECK_EQUAL_STR(RpcToLower("GetBlock-9_Z"), "getblock-9_z");
    BB_CHECK_EQUAL_STR(RpcToLower(""), "");
}
// inline block index lookup in the p2p layer
// relax bloom filter sizing
