#include "harness.h"

#include <string>

#include "net_address.h"

namespace {

const uint16 TEST_DEFAULT_PORT = 7001;

CService MakeService(unsigned char a, unsigned char b, unsigned char c, unsigned char d,
                     uint16 port) {
    unsigned char ip[NET_IPV4_SIZE];
    ip[0] = a;
    ip[1] = b;
    ip[2] = c;
    ip[3] = d;
    return CService(ip, port);
}

bool Parses(const char* text) {
    CService s;
    return s.SetString(text, TEST_DEFAULT_PORT);
}

}

BB_TEST(net_address_null_by_default) {
    CService s;
    BB_CHECK(s.IsNull());
    BB_CHECK(s.m_port == 0);
    BB_CHECK_EQUAL_STR(s.ToString(), "0.0.0.0:0");
    BB_CHECK_EQUAL_STR(s.ToStringIp(), "0.0.0.0");

    CService t = MakeService(1, 2, 3, 4, 5);
    BB_CHECK(!t.IsNull());
    t.SetNull();
    BB_CHECK(t.IsNull());

    // A port alone makes the endpoint non-null.
    CService p = MakeService(0, 0, 0, 0, 9);
    BB_CHECK(!p.IsNull());

    // A missing address pointer yields the zero address.
    CService n(NULL, 77);
    BB_CHECK_EQUAL_STR(n.ToString(), "0.0.0.0:77");
}

BB_TEST(net_address_parse_plain_and_with_port) {
    CService s;
    BB_CHECK(s.SetString("1.2.3.4", TEST_DEFAULT_PORT));
    BB_CHECK_EQUAL_STR(s.ToString(), "1.2.3.4:7001");
    BB_CHECK_EQUAL_STR(s.ToStringIp(), "1.2.3.4");

    BB_CHECK(s.SetString("10.20.30.40:80", TEST_DEFAULT_PORT));
    BB_CHECK_EQUAL_STR(s.ToString(), "10.20.30.40:80");
    BB_CHECK(s.m_port == 80);

    BB_CHECK(s.SetString("255.255.255.255:65535", TEST_DEFAULT_PORT));
    BB_CHECK_EQUAL_STR(s.ToString(), "255.255.255.255:65535");

    BB_CHECK(s.SetString("0.0.0.0:0", TEST_DEFAULT_PORT));
    BB_CHECK(s.IsNull());
}

BB_TEST(net_address_parse_rejects_malformed) {
    BB_CHECK(!Parses(""));
    BB_CHECK(!Parses("1.2.3"));
    BB_CHECK(!Parses("1.2.3.4.5"));
    BB_CHECK(!Parses("256.1.1.1"));
    BB_CHECK(!Parses("1.2.3.999"));
    BB_CHECK(!Parses("1.2.3.4:"));
    BB_CHECK(!Parses("1.2.3.4:65536"));
    BB_CHECK(!Parses("1.2.3.4:123456"));
    BB_CHECK(!Parses("1.2.3.4:8x"));
    BB_CHECK(!Parses("1.2.3.4:-1"));
    BB_CHECK(!Parses("a.b.c.d"));
    BB_CHECK(!Parses(" 1.2.3.4"));
    BB_CHECK(!Parses("1.2.3.4 "));
    BB_CHECK(!Parses("1..3.4"));
    BB_CHECK(!Parses(".1.2.3"));
    BB_CHECK(!Parses("1.2.3."));
    BB_CHECK(!Parses("01.2.3.4"));
    BB_CHECK(!Parses("1.2.3.4:080"));
    BB_CHECK(!Parses(":80"));
    BB_CHECK(!Parses("1.2.3.4:5:6"));
    BB_CHECK(!Parses("example.invalid"));
}

BB_TEST(net_address_failed_parse_keeps_value) {
    CService s = MakeService(9, 8, 7, 6, 5);
    BB_CHECK(!s.SetString("9.8.7.600:1", TEST_DEFAULT_PORT));
    BB_CHECK_EQUAL_STR(s.ToString(), "9.8.7.6:5");
}

BB_TEST(net_address_text_roundtrip) {
    const char* samples[] = { "0.0.0.1:1", "127.0.0.1:7813", "192.168.0.254:65535",
                              "203.0.113.9:17813" };
    for (size_t i = 0; i < sizeof(samples) / sizeof(samples[0]); i++) {
        CService s;
        BB_CHECK(s.SetString(samples[i], TEST_DEFAULT_PORT));
        BB_CHECK_EQUAL_STR(s.ToString(), samples[i]);
        CService again;
        BB_CHECK(again.SetString(s.ToString(), 0));
        BB_CHECK(again == s);
    }
}

BB_TEST(net_address_private_ranges) {
    BB_CHECK(MakeService(10, 0, 0, 0, 1).IsPrivate());
    BB_CHECK(MakeService(10, 255, 255, 255, 1).IsPrivate());
    BB_CHECK(!MakeService(9, 255, 255, 255, 1).IsPrivate());
    BB_CHECK(!MakeService(11, 0, 0, 0, 1).IsPrivate());

    BB_CHECK(!MakeService(172, 15, 255, 255, 1).IsPrivate());
    BB_CHECK(MakeService(172, 16, 0, 0, 1).IsPrivate());
    BB_CHECK(MakeService(172, 31, 255, 255, 1).IsPrivate());
    BB_CHECK(!MakeService(172, 32, 0, 0, 1).IsPrivate());

    BB_CHECK(MakeService(192, 168, 0, 0, 1).IsPrivate());
    BB_CHECK(MakeService(192, 168, 255, 255, 1).IsPrivate());
    BB_CHECK(!MakeService(192, 167, 1, 1, 1).IsPrivate());
    BB_CHECK(!MakeService(192, 169, 1, 1, 1).IsPrivate());
    BB_CHECK(!MakeService(193, 168, 1, 1, 1).IsPrivate());

    BB_CHECK(MakeService(169, 254, 0, 1, 1).IsPrivate());
    BB_CHECK(!MakeService(169, 253, 0, 1, 1).IsPrivate());
    BB_CHECK(!MakeService(169, 255, 0, 1, 1).IsPrivate());

    BB_CHECK(!MakeService(127, 0, 0, 1, 1).IsPrivate());
}

BB_TEST(net_address_loopback_and_routable) {
    BB_CHECK(MakeService(127, 0, 0, 1, 1).IsLoopback());
    BB_CHECK(MakeService(127, 255, 255, 255, 1).IsLoopback());
    BB_CHECK(!MakeService(126, 0, 0, 1, 1).IsLoopback());
    BB_CHECK(!MakeService(128, 0, 0, 1, 1).IsLoopback());

    BB_CHECK(!CService().IsRoutable());
    BB_CHECK(!MakeService(127, 0, 0, 1, 1).IsRoutable());
    BB_CHECK(!MakeService(10, 1, 2, 3, 1).IsRoutable());
    BB_CHECK(!MakeService(192, 168, 1, 1, 1).IsRoutable());
    BB_CHECK(!MakeService(169, 254, 1, 1, 1).IsRoutable());
    BB_CHECK(!MakeService(0, 1, 2, 3, 1).IsRoutable());
    BB_CHECK(!MakeService(224, 0, 0, 1, 1).IsRoutable());
    BB_CHECK(!MakeService(240, 0, 0, 1, 1).IsRoutable());
    BB_CHECK(!MakeService(255, 255, 255, 255, 1).IsRoutable());

    BB_CHECK(MakeService(1, 0, 0, 1, 1).IsRoutable());
    BB_CHECK(MakeService(126, 255, 255, 255, 1).IsRoutable());
    BB_CHECK(MakeService(128, 0, 0, 1, 1).IsRoutable());
    BB_CHECK(MakeService(172, 32, 0, 1, 1).IsRoutable());
    BB_CHECK(MakeService(223, 255, 255, 255, 1).IsRoutable());
}

BB_TEST(net_address_number_and_group) {
    CService s = MakeService(1, 2, 3, 4, 5);
    BB_CHECK(s.GetIpNumber() == 0x01020304u);
    BB_CHECK(s.GetGroup() == 0x0102u);

    CService top = MakeService(255, 254, 253, 252, 0);
    BB_CHECK(top.GetIpNumber() == 0xfffefdfcu);
    BB_CHECK(top.GetGroup() == 0xfffeu);

    // Same /16, different hosts and ports.
    BB_CHECK(MakeService(45, 67, 1, 1, 1).GetGroup() == MakeService(45, 67, 200, 9, 2).GetGroup());
    BB_CHECK(MakeService(45, 67, 1, 1, 1).GetGroup() != MakeService(45, 68, 1, 1, 1).GetGroup());
    BB_CHECK(CService().GetIpNumber() == 0u);
}

BB_TEST(net_address_comparison) {
    CService a = MakeService(1, 2, 3, 4, 10);
    CService b = MakeService(1, 2, 3, 4, 10);
    CService portAbove = MakeService(1, 2, 3, 4, 11);
    CService ipAbove = MakeService(1, 2, 3, 5, 1);
    CService highByte = MakeService(200, 0, 0, 0, 1);

    BB_CHECK(a == b);
    BB_CHECK(!(a != b));
    BB_CHECK(a != portAbove);
    BB_CHECK(a != ipAbove);

    BB_CHECK(!(a < b));
    BB_CHECK(a < portAbove);
    BB_CHECK(!(portAbove < a));
    BB_CHECK(portAbove < ipAbove);
    BB_CHECK(!(ipAbove < portAbove));
    // Bytes compare as unsigned values.
    BB_CHECK(ipAbove < highByte);
    BB_CHECK(!(highByte < ipAbove));
}

BB_TEST(net_address_lookup_literal) {
    CService out;
    BB_CHECK(LookupHost("127.0.0.1", 4321, out));
    BB_CHECK_EQUAL_STR(out.ToString(), "127.0.0.1:4321");

    BB_CHECK(LookupHost("127.0.0.1:1234", 4321, out));
    BB_CHECK_EQUAL_STR(out.ToString(), "127.0.0.1:1234");

    CService untouched = MakeService(5, 5, 5, 5, 5);
    BB_CHECK(!LookupHost("", 4321, untouched));
    BB_CHECK(!LookupHost("127.0.0.1:port", 4321, untouched));
    BB_CHECK(!LookupHost("127.0.0.1:70000", 4321, untouched));
    BB_CHECK(!LookupHost(":4321", 4321, untouched));
    BB_CHECK_EQUAL_STR(untouched.ToString(), "5.5.5.5:5");
}
// reorder OpenSSL RAND seeding under load
// guard Base58Check round trip on 32-bit builds
// refactor fee estimation sample
// fix version message parse
// consolidate peer handshake validation
