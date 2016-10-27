#include "harness.h"

#include <string>

#include "core_limits.h"
#include "core_serialize.h"
#include "net_address.h"
#include "peer_version.h"

namespace {

const uint16 TEST_PORT = 7813;

// Fixed fields of a "hello": version, services, time, endpoint, nonce,
// one-byte agent length and height.
const size_t HELLO_FIXED_SIZE = 4 + 8 + 8 + 6 + 8 + 1 + 4;

CService MakeService(unsigned char a, unsigned char b, unsigned char c, unsigned char d) {
    unsigned char ip[NET_IPV4_SIZE];
    ip[0] = a;
    ip[1] = b;
    ip[2] = c;
    ip[3] = d;
    return CService(ip, TEST_PORT);
}

CVersionMessage MakeHello(const std::string& agent) {
    CVersionMessage hello;
    hello.m_version = PROTOCOL_VERSION;
    hello.m_services = NODE_LEDGER;
    hello.m_time = 1700000123LL;
    hello.m_addrRecv = MakeService(8, 1, 2, 3);
    hello.m_nonce = 0x1122334455667788ULL;
    hello.m_agent = agent;
    hello.m_startHeight = 4321;
    return hello;
}

}

BB_TEST(peer_version_default_is_null) {
    CVersionMessage hello;
    BB_CHECK(hello.m_version == 0);
    BB_CHECK(hello.m_services == 0);
    BB_CHECK(hello.m_time == 0);
    BB_CHECK(hello.m_nonce == 0);
    BB_CHECK(hello.m_agent.empty());
    BB_CHECK(hello.m_startHeight == 0);
}

BB_TEST(peer_version_round_trip) {
    CVersionMessage hello = MakeHello("/bitbux:test/");
    CDataStream s;
    s << hello;
    BB_CHECK(s.Size() == HELLO_FIXED_SIZE + hello.m_agent.size());

    CVersionMessage parsed;
    BB_CHECK(ParseVersionMessage(s, parsed));
    BB_CHECK(s.Empty());
    BB_CHECK(parsed.m_version == hello.m_version);
    BB_CHECK(parsed.m_services == hello.m_services);
    BB_CHECK(parsed.m_time == hello.m_time);
    BB_CHECK(parsed.m_addrRecv == hello.m_addrRecv);
    BB_CHECK(parsed.m_nonce == hello.m_nonce);
    BB_CHECK_EQUAL_STR(parsed.m_agent, hello.m_agent);
    BB_CHECK(parsed.m_startHeight == hello.m_startHeight);
}

BB_TEST(peer_version_round_trip_extremes) {
    // Empty agent, negative height, negative time.
    CVersionMessage hello = MakeHello("");
    hello.m_startHeight = -1;
    hello.m_time = -5;
    hello.m_services = 0xffffffffffffffffULL;
    CDataStream s;
    s << hello;
    BB_CHECK(s.Size() == HELLO_FIXED_SIZE);

    CVersionMessage parsed;
    BB_CHECK(ParseVersionMessage(s, parsed));
    BB_CHECK(parsed.m_agent.empty());
    BB_CHECK(parsed.m_startHeight == -1);
    BB_CHECK(parsed.m_time == -5);
    BB_CHECK(parsed.m_services == 0xffffffffffffffffULL);
}

BB_TEST(peer_version_agent_length_limit) {
    // Exactly the limit is fine.
    CVersionMessage atLimit = MakeHello(std::string(MAX_AGENT_LENGTH, 'a'));
    CDataStream good;
    good << atLimit;
    CVersionMessage parsed;
    BB_CHECK(ParseVersionMessage(good, parsed));
    BB_CHECK(parsed.m_agent.size() == MAX_AGENT_LENGTH);

    // One byte more is refused and leaves nothing behind.
    CVersionMessage tooLong = MakeHello(std::string(MAX_AGENT_LENGTH + 1, 'a'));
    CDataStream bad;
    bad << tooLong;
    CVersionMessage rejected;
    BB_CHECK(!ParseVersionMessage(bad, rejected));
    BB_CHECK(rejected.m_version == 0);
    BB_CHECK(rejected.m_agent.empty());
}

BB_TEST(peer_version_truncated_payload) {
    CVersionMessage hello = MakeHello("/agent/");
    CDataStream full;
    full << hello;
    ByteVec bytes = full.ToVector();
    BB_CHECK(!bytes.empty());

    // Every proper prefix of the payload must be refused.
    for (size_t len = 0; len < bytes.size(); len++) {
        CDataStream cut;
        if (len > 0) {
            cut.Write(&bytes[0], len);
        }
        CVersionMessage parsed;
        BB_CHECK(!ParseVersionMessage(cut, parsed));
    }
}

BB_TEST(peer_version_trailing_bytes_tolerated) {
    CVersionMessage hello = MakeHello("/agent/");
    CDataStream s;
    s << hello;
    s << (uint32)0xdeadbeef;
    CVersionMessage parsed;
    BB_CHECK(ParseVersionMessage(s, parsed));
    BB_CHECK(parsed.m_startHeight == hello.m_startHeight);
    BB_CHECK(s.Size() == 4);
}

BB_TEST(peer_version_sanitize_agent) {
    BB_CHECK_EQUAL_STR(SanitizeAgent("/bitbux:0.1.0/"), "/bitbux:0.1.0/");
    BB_CHECK_EQUAL_STR(SanitizeAgent(""), "");

    std::string dirty = "a";
    dirty += '\n';
    dirty += "b";
    dirty += (char)0x7f;
    dirty += (char)0x80;
    dirty += " ~";
    BB_CHECK_EQUAL_STR(SanitizeAgent(dirty), "a?b?? ~");

    std::string withNul = "x";
    withNul += '\0';
    withNul += "y";
    BB_CHECK_EQUAL_STR(SanitizeAgent(withNul), "x?y");

    std::string huge(MAX_AGENT_LENGTH * 2, 'z');
    BB_CHECK(SanitizeAgent(huge).size() == MAX_AGENT_LENGTH);
}
// tidy compact block fill
// reorder amount formatting under load
// guard checkqueue batching for older peers
// simplify key pool refill during reindex
// clarify version message parse
