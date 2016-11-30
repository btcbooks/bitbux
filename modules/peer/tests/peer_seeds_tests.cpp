#include "harness.h"

#include <string>
#include <vector>

#include "core_chain_params.h"
#include "net_address.h"
#include "util_file.h"
#include "util_path.h"
#include "util_time.h"
#include "peer_addr_man.h"
#include "peer_manager.h"
#include "peer_seeds.h"

namespace {

const int64 TEST_NOW = 1700000000LL;
const uint16 DEFAULT_PORT = 7813;

CService MakeService(unsigned char a, unsigned char b, unsigned char c, unsigned char d,
                     uint16 port) {
    unsigned char ip[NET_IPV4_SIZE];
    ip[0] = a;
    ip[1] = b;
    ip[2] = c;
    ip[3] = d;
    return CService(ip, port);
}

}

BB_TEST(peer_seeds_clean_line) {
    BB_CHECK_EQUAL_STR(CleanSeedLine("8.1.2.3:7000"), "8.1.2.3:7000");
    BB_CHECK_EQUAL_STR(CleanSeedLine("  8.1.2.3:7000  # first node"), "8.1.2.3:7000");
    BB_CHECK_EQUAL_STR(CleanSeedLine("\t8.1.2.3\r"), "8.1.2.3");
    BB_CHECK_EQUAL_STR(CleanSeedLine("# only a comment"), "");
    BB_CHECK_EQUAL_STR(CleanSeedLine("   #indented comment"), "");
    BB_CHECK_EQUAL_STR(CleanSeedLine(""), "");
    BB_CHECK_EQUAL_STR(CleanSeedLine(" \t \r"), "");
    BB_CHECK_EQUAL_STR(CleanSeedLine("8.1.2.3#glued comment"), "8.1.2.3");
}

BB_TEST(peer_seeds_parse_line) {
    CService service;
    BB_CHECK(ParseSeedLine("8.1.2.3", DEFAULT_PORT, false, service));
    BB_CHECK(service == MakeService(8, 1, 2, 3, DEFAULT_PORT));

    BB_CHECK(ParseSeedLine("8.1.2.3:9000", DEFAULT_PORT, false, service));
    BB_CHECK(service == MakeService(8, 1, 2, 3, 9000));

    // The default port follows the caller.
    BB_CHECK(ParseSeedLine("8.1.2.3", 17813, false, service));
    BB_CHECK(service.m_port == 17813);

    // Private addresses are fine for a seed: the operator chose them.
    BB_CHECK(ParseSeedLine("10.0.0.5:7813", DEFAULT_PORT, false, service));
    BB_CHECK(service == MakeService(10, 0, 0, 5, 7813));
}

BB_TEST(peer_seeds_parse_line_rejects) {
    CService service;
    BB_CHECK(!ParseSeedLine("", DEFAULT_PORT, false, service));
    BB_CHECK(service.IsNull());
    BB_CHECK(!ParseSeedLine("two words", DEFAULT_PORT, false, service));
    BB_CHECK(!ParseSeedLine("8.1.2.3 9000", DEFAULT_PORT, false, service));
    BB_CHECK(!ParseSeedLine("example", DEFAULT_PORT, false, service));
    BB_CHECK(!ParseSeedLine("999.1.2.3", DEFAULT_PORT, false, service));
    BB_CHECK(!ParseSeedLine("8.1.2.3:99999", DEFAULT_PORT, false, service));
    BB_CHECK(!ParseSeedLine("8.1.2.3:port", DEFAULT_PORT, false, service));
    BB_CHECK(service.IsNull());

    // No port in the line and none to fall back to.
    BB_CHECK(!ParseSeedLine("8.1.2.3", 0, false, service));

    // Longer than any address can be.
    std::string longLine(SEED_MAX_LINE_LENGTH + 1, '1');
    BB_CHECK(!ParseSeedLine(longLine, DEFAULT_PORT, false, service));
}

BB_TEST(peer_seeds_parse_text) {
    std::string text;
    text += "# seeds of the test\n";
    text += "\n";
    text += "8.1.2.3\n";
    text += "   8.1.2.4:9000   # with a port\r\n";
    text += "two words\n";
    text += "\t\n";
    text += "example\n";
    text += "8.1.2.3:7813\n";
    text += "8.1.2.5";

    std::vector<CService> seeds;
    unsigned int bad = ParseSeedText(text, DEFAULT_PORT, false, seeds);
    BB_CHECK(bad == 2);
    // The fourth address repeats the first one with the port spelled out.
    BB_CHECK(seeds.size() == 3);
    if (seeds.size() == 3) {
        BB_CHECK(seeds[0] == MakeService(8, 1, 2, 3, DEFAULT_PORT));
        BB_CHECK(seeds[1] == MakeService(8, 1, 2, 4, 9000));
        BB_CHECK(seeds[2] == MakeService(8, 1, 2, 5, DEFAULT_PORT));
    }

    // Parsing appends to what is already there and still avoids repeats.
    bad = ParseSeedText("8.1.2.5\n8.1.2.6\n", DEFAULT_PORT, false, seeds);
    BB_CHECK(bad == 0);
    BB_CHECK(seeds.size() == 4);
}

BB_TEST(peer_seeds_parse_text_empty_inputs) {
    std::vector<CService> seeds;
    BB_CHECK(ParseSeedText("", DEFAULT_PORT, false, seeds) == 0);
    BB_CHECK(ParseSeedText("\n\n\n", DEFAULT_PORT, false, seeds) == 0);
    BB_CHECK(ParseSeedText("# a\n# b", DEFAULT_PORT, false, seeds) == 0);
    BB_CHECK(seeds.empty());
}

BB_TEST(peer_seeds_builtin_lists_are_well_formed) {
    // Whatever the lists contain, every line must be understood.
    SelectParams(NETWORK_MAIN);
    std::vector<CService> mainSeeds;
    BB_CHECK(ParseSeedText(BuiltinSeedText(), Params().m_defaultPort, false, mainSeeds) == 0);

    SelectParams(NETWORK_REGNET);
    std::vector<CService> regnetSeeds;
    BB_CHECK(ParseSeedText(BuiltinSeedText(), Params().m_defaultPort, false, regnetSeeds) == 0);
    BB_CHECK(regnetSeeds.empty());
    SelectParams(NETWORK_MAIN);
}

BB_TEST(peer_seeds_load_from_file) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    std::string dir = TestTempDir("peer_seeds_load");
    std::string path = PathJoin(dir, SEEDS_FILE_NAME);

    // The built-in list alone, counted so that the test does not depend on
    // its content.
    CAddrMan builtinOnly;
    unsigned int builtin = LoadSeeds(path, builtinOnly);
    BB_CHECK(builtinOnly.Size() == builtin);

    const std::string text =
        "# operator seeds\n"
        "8.1.2.3\n"
        "\n"
        "10.0.0.5:9000  # inside our own network\n"
        "8.1.2.3:7813\n";
    BB_CHECK(WriteFileAtomic(path, (const unsigned char*)text.c_str(), text.size()));

    CAddrMan table;
    unsigned int added = LoadSeeds(path, table);
    BB_CHECK(added == builtin + 2);
    BB_CHECK(table.Size() == builtin + 2);

    CAddrInfo info;
    BB_CHECK(table.Lookup(MakeService(8, 1, 2, 3, Params().m_defaultPort), info));
    BB_CHECK(info.m_addr.m_time == (uint32)TEST_NOW);
    BB_CHECK(table.Lookup(MakeService(10, 0, 0, 5, 9000), info));

    // Loading again adds nothing new.
    BB_CHECK(LoadSeeds(path, table) == 0);
    BB_CHECK(table.Size() == builtin + 2);

    TestRemoveDir(dir);
    SetMockTime(0);
}
// fix datadir path build
// consolidate logging categories
// consolidate block index lookup during reindex
// clean up checkqueue batching
// tidy coinbase split on 32-bit builds
// rename shutdown sequence during reindex
// tidy script cache for older peers
// inline bloom filter sizing
// tighten logging categories in the p2p layer
// drop block index lookup
