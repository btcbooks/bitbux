#include "harness.h"

#include <string>
#include <vector>

#include "net_address.h"
#include "rpc_acl.h"

namespace {

const uint16 TEST_PORT = 1234;

CService Endpoint(unsigned char a, unsigned char b, unsigned char c, unsigned char d)
{
    unsigned char ip[NET_IPV4_SIZE];
    ip[0] = a;
    ip[1] = b;
    ip[2] = c;
    ip[3] = d;
    return CService(ip, TEST_PORT);
}

}

BB_TEST(rpc_acl_empty_allows_nothing)
{
    CRpcAcl acl;
    BB_CHECK(acl.Size() == 0);
    BB_CHECK(!acl.Allows(Endpoint(127, 0, 0, 1)));
    BB_CHECK(!acl.Allows(Endpoint(0, 0, 0, 0)));
}

BB_TEST(rpc_acl_exact_address)
{
    CRpcAcl acl;
    BB_CHECK(acl.AddPattern("192.168.1.10"));
    BB_CHECK(acl.Size() == 1);
    BB_CHECK(acl.Allows(Endpoint(192, 168, 1, 10)));
    BB_CHECK(!acl.Allows(Endpoint(192, 168, 1, 11)));
    BB_CHECK(!acl.Allows(Endpoint(192, 168, 2, 10)));
    BB_CHECK(!acl.Allows(Endpoint(193, 168, 1, 10)));
    BB_CHECK(!acl.Allows(Endpoint(10, 1, 168, 192)));

    // Surrounding blanks are ignored; extreme octet values are fine.
    BB_CHECK(acl.AddPattern("  255.255.255.255\t"));
    BB_CHECK(acl.AddPattern("0.0.0.0"));
    BB_CHECK(acl.Allows(Endpoint(255, 255, 255, 255)));
    BB_CHECK(acl.Allows(Endpoint(0, 0, 0, 0)));
    BB_CHECK(!acl.Allows(Endpoint(0, 0, 0, 1)));
}

BB_TEST(rpc_acl_wildcard_octets)
{
    CRpcAcl acl;
    BB_CHECK(acl.AddPattern("10.20.30.*"));
    BB_CHECK(acl.Allows(Endpoint(10, 20, 30, 0)));
    BB_CHECK(acl.Allows(Endpoint(10, 20, 30, 255)));
    BB_CHECK(!acl.Allows(Endpoint(10, 20, 31, 0)));

    CRpcAcl wide;
    BB_CHECK(wide.AddPattern("172.*.*.*"));
    BB_CHECK(wide.Allows(Endpoint(172, 0, 0, 0)));
    BB_CHECK(wide.Allows(Endpoint(172, 255, 3, 9)));
    BB_CHECK(!wide.Allows(Endpoint(173, 0, 0, 0)));

    CRpcAcl middle;
    BB_CHECK(middle.AddPattern("10.*.0.1"));
    BB_CHECK(middle.Allows(Endpoint(10, 77, 0, 1)));
    BB_CHECK(!middle.Allows(Endpoint(10, 77, 0, 2)));
    BB_CHECK(!middle.Allows(Endpoint(10, 77, 1, 1)));

    CRpcAcl any;
    BB_CHECK(any.AddPattern("*.*.*.*"));
    BB_CHECK(any.Allows(Endpoint(8, 8, 8, 8)));
}

BB_TEST(rpc_acl_prefix_lengths)
{
    CRpcAcl acl;
    BB_CHECK(acl.AddPattern("192.168.0.0/16"));
    BB_CHECK(acl.Allows(Endpoint(192, 168, 0, 0)));
    BB_CHECK(acl.Allows(Endpoint(192, 168, 255, 255)));
    BB_CHECK(!acl.Allows(Endpoint(192, 169, 0, 0)));
    BB_CHECK(!acl.Allows(Endpoint(192, 167, 255, 255)));

    // A prefix that does not end on an octet boundary: 10.0.0.0 - 10.0.0.127.
    CRpcAcl half;
    BB_CHECK(half.AddPattern("10.0.0.0/25"));
    BB_CHECK(half.Allows(Endpoint(10, 0, 0, 127)));
    BB_CHECK(!half.Allows(Endpoint(10, 0, 0, 128)));

    // Host bits in the pattern are ignored.
    CRpcAcl hostBits;
    BB_CHECK(hostBits.AddPattern("10.1.2.3/8"));
    BB_CHECK(hostBits.Allows(Endpoint(10, 200, 200, 200)));
    BB_CHECK(!hostBits.Allows(Endpoint(11, 1, 2, 3)));

    CRpcAcl exact;
    BB_CHECK(exact.AddPattern("10.1.2.3/32"));
    BB_CHECK(exact.Allows(Endpoint(10, 1, 2, 3)));
    BB_CHECK(!exact.Allows(Endpoint(10, 1, 2, 2)));

    CRpcAcl everything;
    BB_CHECK(everything.AddPattern("1.2.3.4/0"));
    BB_CHECK(everything.Allows(Endpoint(200, 100, 50, 25)));

    CRpcAcl oneBit;
    BB_CHECK(oneBit.AddPattern("128.0.0.0/1"));
    BB_CHECK(oneBit.Allows(Endpoint(255, 0, 0, 0)));
    BB_CHECK(!oneBit.Allows(Endpoint(127, 255, 255, 255)));
}

BB_TEST(rpc_acl_malformed_patterns)
{
    static const char* const BAD[] = {
        "", "   ", "localhost", "1.2.3", "1.2.3.4.5", "1.2.3.", ".1.2.3", "1..2.3",
        "256.1.1.1", "1.2.3.1000", "1.2.3.-4", "1.2.3.+4", "1.2.3.4a", "a.b.c.d",
        "01.2.3.4", "1.2.3.4/", "1.2.3.4/33", "1.2.3.4/-1", "1.2.3.4/x", "1.2.3.4/024",
        "1.2.3.4/8/8", "1.2.3.*/24", "1.2.3.**", "1.2.3.4 5", "1,2,3,4", "*"
    };
    CRpcAcl acl;
    for (size_t i = 0; i < sizeof(BAD) / sizeof(BAD[0]); ++i) {
        BB_CHECK(!acl.AddPattern(BAD[i]));
    }
    // Nothing was added by the refused patterns.
    BB_CHECK(acl.Size() == 0);
    BB_CHECK(!acl.Allows(Endpoint(1, 2, 3, 4)));
}

BB_TEST(rpc_acl_build_from_settings)
{
    CRpcAcl acl;
    std::string error;

    // No patterns configured: the local host only.
    std::vector<std::string> none;
    BB_CHECK(RpcBuildAcl(none, acl, &error));
    BB_CHECK(acl.Size() == 1);
    BB_CHECK(acl.Allows(Endpoint(127, 0, 0, 1)));
    BB_CHECK(!acl.Allows(Endpoint(127, 0, 0, 2)));
    BB_CHECK(!acl.Allows(Endpoint(192, 168, 1, 1)));

    // Configured patterns replace the default.
    std::vector<std::string> patterns;
    patterns.push_back("192.168.1.*");
    patterns.push_back("10.0.0.0/8");
    BB_CHECK(RpcBuildAcl(patterns, acl, &error));
    BB_CHECK(acl.Size() == 2);
    BB_CHECK(acl.Allows(Endpoint(192, 168, 1, 77)));
    BB_CHECK(acl.Allows(Endpoint(10, 9, 8, 7)));
    BB_CHECK(!acl.Allows(Endpoint(127, 0, 0, 1)));

    // One malformed pattern fails the whole list and names it.
    patterns.push_back("10.0.0.0/40");
    error.clear();
    BB_CHECK(!RpcBuildAcl(patterns, acl, &error));
    BB_CHECK(error.find("10.0.0.0/40") != std::string::npos);
    BB_CHECK(acl.Size() == 0);

    acl.AddPattern("1.1.1.1");
    acl.Clear();
    BB_CHECK(acl.Size() == 0);
}
// harden ban score accounting during reindex
// harden headers sync window under load
// clarify tx relay filter
// guard addr relay
