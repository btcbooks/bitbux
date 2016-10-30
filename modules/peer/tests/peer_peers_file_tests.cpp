#include "harness.h"

#include <string>
#include <vector>

#include "core_chain_params.h"
#include "core_data_stream.h"
#include "core_serialize.h"
#include "crypto_sha256d.h"
#include "net_address.h"
#include "util_file.h"
#include "util_path.h"
#include "util_time.h"
#include "peer_addr_info.h"
#include "peer_addr_man.h"
#include "peer_manager.h"
#include "peer_peers_file.h"

namespace {

const int64 TEST_NOW = 1700000000LL;
const uint16 TEST_PORT = 7813;

CService MakeService(unsigned char a, unsigned char b, unsigned char c, unsigned char d) {
    unsigned char ip[NET_IPV4_SIZE];
    ip[0] = a;
    ip[1] = b;
    ip[2] = c;
    ip[3] = d;
    return CService(ip, TEST_PORT);
}

std::vector<CAddrInfo> SampleEntries() {
    std::vector<CAddrInfo> entries;
    for (unsigned char i = 1; i <= 3; i++) {
        CAddress addr(MakeService(8, 1, 2, i), NODE_LEDGER, (uint32)(TEST_NOW - i));
        CAddrInfo info(addr, MakeService(8, 7, 7, i));
        info.m_attempts = (int32)i;
        info.m_lastTry = TEST_NOW - 100 * (int64)i;
        info.m_lastSuccess = TEST_NOW - 1000 * (int64)i;
        entries.push_back(info);
    }
    return entries;
}

bool SameInfo(const CAddrInfo& a, const CAddrInfo& b) {
    return a.m_addr.m_service == b.m_addr.m_service && a.m_addr.m_services == b.m_addr.m_services &&
           a.m_addr.m_time == b.m_addr.m_time && a.m_source == b.m_source &&
           a.m_attempts == b.m_attempts && a.m_lastTry == b.m_lastTry &&
           a.m_lastSuccess == b.m_lastSuccess;
}

// Builds an image with an arbitrary header and a correct checksum, to
// reach the checks that come after the checksum.
ByteVec ImageWithHeader(uint32 version, uint32 count, const std::vector<CAddrInfo>& entries) {
    CDataStream s;
    s.Write(Params().m_magic, PEERS_FILE_MAGIC_SIZE);
    s << version;
    s << count;
    for (size_t i = 0; i < entries.size(); i++) {
        s << entries[i];
    }
    unsigned char checksum[PEERS_FILE_CHECKSUM_SIZE];
    Checksum4(s.Data(), s.Size(), checksum);
    s.Write(checksum, PEERS_FILE_CHECKSUM_SIZE);
    return s.ToVector();
}

}

BB_TEST(peer_peers_file_empty_image) {
    SelectParams(NETWORK_MAIN);
    std::vector<CAddrInfo> none;
    ByteVec image;
    EncodePeers(none, image);
    BB_CHECK(image.size() == PEERS_FILE_MIN_SIZE);
    BB_CHECK(image[0] == Params().m_magic[0]);
    BB_CHECK(image[3] == Params().m_magic[3]);

    std::vector<CAddrInfo> parsed;
    parsed.push_back(CAddrInfo());
    std::string reason;
    BB_CHECK(DecodePeers(image, parsed, &reason));
    BB_CHECK(parsed.empty());
}

BB_TEST(peer_peers_file_image_round_trip) {
    SelectParams(NETWORK_MAIN);
    std::vector<CAddrInfo> entries = SampleEntries();
    ByteVec image;
    EncodePeers(entries, image);
    BB_CHECK(image.size() == PEERS_FILE_MIN_SIZE + entries.size() * ADDR_INFO_SERIALIZED_SIZE);

    // The image built by hand from the documented layout is identical.
    BB_CHECK(image == ImageWithHeader(PEERS_FILE_VERSION, (uint32)entries.size(), entries));

    std::vector<CAddrInfo> parsed;
    BB_CHECK(DecodePeers(image, parsed, NULL));
    BB_CHECK(parsed.size() == entries.size());
    for (size_t i = 0; i < parsed.size() && i < entries.size(); i++) {
        BB_CHECK(SameInfo(parsed[i], entries[i]));
    }
}

BB_TEST(peer_peers_file_corrupted_bytes) {
    SelectParams(NETWORK_MAIN);
    std::vector<CAddrInfo> entries = SampleEntries();
    ByteVec image;
    EncodePeers(entries, image);

    // A flipped bit anywhere, checksum included, is noticed.
    for (size_t i = 0; i < image.size(); i++) {
        ByteVec damaged = image;
        damaged[i] ^= 0x01;
        std::vector<CAddrInfo> parsed;
        std::string reason;
        BB_CHECK(!DecodePeers(damaged, parsed, &reason));
        BB_CHECK(!reason.empty());
        BB_CHECK(parsed.empty());
    }
}

BB_TEST(peer_peers_file_wrong_magic) {
    // Written on the regression network, read on the main network.
    SelectParams(NETWORK_REGNET);
    std::vector<CAddrInfo> entries = SampleEntries();
    ByteVec image;
    EncodePeers(entries, image);
    std::vector<CAddrInfo> parsed;
    BB_CHECK(DecodePeers(image, parsed, NULL));

    SelectParams(NETWORK_MAIN);
    std::string reason;
    BB_CHECK(!DecodePeers(image, parsed, &reason));
    BB_CHECK_EQUAL_STR(reason, "file belongs to another network");
    BB_CHECK(parsed.empty());
}

BB_TEST(peer_peers_file_truncated) {
    SelectParams(NETWORK_MAIN);
    std::vector<CAddrInfo> entries = SampleEntries();
    ByteVec image;
    EncodePeers(entries, image);

    for (size_t len = 0; len < image.size(); len++) {
        ByteVec cut(image.begin(), image.begin() + len);
        std::vector<CAddrInfo> parsed;
        BB_CHECK(!DecodePeers(cut, parsed, NULL));
    }

    // Extra bytes at the end are refused as well.
    ByteVec longer = image;
    longer.push_back(0);
    std::vector<CAddrInfo> parsed;
    BB_CHECK(!DecodePeers(longer, parsed, NULL));
}

BB_TEST(peer_peers_file_header_checks) {
    SelectParams(NETWORK_MAIN);
    std::vector<CAddrInfo> none;
    std::vector<CAddrInfo> entries = SampleEntries();
    std::vector<CAddrInfo> parsed;
    std::string reason;

    // Sanity of the helper: a correct header is accepted.
    BB_CHECK(DecodePeers(ImageWithHeader(PEERS_FILE_VERSION, 0, none), parsed, &reason));

    BB_CHECK(!DecodePeers(ImageWithHeader(PEERS_FILE_VERSION + 1, 0, none), parsed, &reason));
    BB_CHECK_EQUAL_STR(reason, "unknown format version");
    BB_CHECK(!DecodePeers(ImageWithHeader(0, 0, none), parsed, &reason));
    BB_CHECK_EQUAL_STR(reason, "unknown format version");

    // Count larger and smaller than what the file holds.
    BB_CHECK(!DecodePeers(ImageWithHeader(PEERS_FILE_VERSION, 5, none), parsed, &reason));
    BB_CHECK_EQUAL_STR(reason, "entry count does not match the file size");
    BB_CHECK(!DecodePeers(ImageWithHeader(PEERS_FILE_VERSION, 2, entries), parsed, &reason));
    BB_CHECK_EQUAL_STR(reason, "entry count does not match the file size");

    // Count beyond the bound of the table.
    BB_CHECK(!DecodePeers(ImageWithHeader(PEERS_FILE_VERSION, (uint32)ADDRMAN_MAX_ENTRIES + 1, none),
                          parsed, &reason));
    BB_CHECK_EQUAL_STR(reason, "entry count is out of bounds");
    BB_CHECK(!DecodePeers(ImageWithHeader(PEERS_FILE_VERSION, 0xffffffff, none), parsed, &reason));
    BB_CHECK_EQUAL_STR(reason, "entry count is out of bounds");
}

BB_TEST(peer_peers_file_save_and_load) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    std::string dir = TestTempDir("peer_peers_file_save");
    std::string path = PathJoin(dir, PEERS_FILE_NAME);

    CAddrMan table;
    BB_CHECK(table.Load(SampleEntries()) == 3);
    BB_CHECK(table.AddConfigured(MakeService(127, 0, 0, 1)));
    BB_CHECK(SavePeersFile(path, table));
    BB_CHECK(FileExists(path));
    BB_CHECK(FileSize(path) == (long long)(PEERS_FILE_MIN_SIZE + 4 * ADDR_INFO_SERIALIZED_SIZE));

    CAddrMan loaded;
    BB_CHECK(LoadPeersFile(path, loaded));
    BB_CHECK(loaded.Size() == 4);
    std::vector<CAddrInfo> entries;
    table.GetEntries(entries);
    for (size_t i = 0; i < entries.size(); i++) {
        CAddrInfo info;
        BB_CHECK(loaded.Lookup(entries[i].m_addr.m_service, info));
        BB_CHECK(SameInfo(info, entries[i]));
    }

    // Saving an empty table and loading it gives an empty table.
    CAddrMan empty;
    BB_CHECK(SavePeersFile(path, empty));
    CAddrMan loadedEmpty;
    BB_CHECK(LoadPeersFile(path, loadedEmpty));
    BB_CHECK(loadedEmpty.Size() == 0);

    TestRemoveDir(dir);
    SetMockTime(0);
}

BB_TEST(peer_peers_file_missing_and_damaged) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    std::string dir = TestTempDir("peer_peers_file_damaged");
    std::string path = PathJoin(dir, PEERS_FILE_NAME);

    // No file yet: nothing to load, nothing wrong.
    CAddrMan fresh;
    BB_CHECK(LoadPeersFile(path, fresh));
    BB_CHECK(fresh.Size() == 0);

    CAddrMan table;
    BB_CHECK(table.Load(SampleEntries()) == 3);
    BB_CHECK(SavePeersFile(path, table));

    // Damage the checksum on disk.
    ByteVec image;
    BB_CHECK(ReadFileBytes(path, image, PEERS_FILE_MAX_SIZE));
    BB_CHECK(image.size() > PEERS_FILE_MIN_SIZE);
    if (!image.empty()) {
        image[image.size() - 1] ^= 0xff;
        BB_CHECK(WriteFileAtomic(path, &image[0], image.size()));
    }
    CAddrMan afterChecksum;
    BB_CHECK(!LoadPeersFile(path, afterChecksum));
    BB_CHECK(afterChecksum.Size() == 0);

    // Cut the file in the middle of an entry.
    if (image.size() > PEERS_FILE_MIN_SIZE) {
        BB_CHECK(WriteFileAtomic(path, &image[0], PEERS_FILE_HEADER_SIZE + 10));
    }
    CAddrMan afterCut;
    BB_CHECK(!LoadPeersFile(path, afterCut));
    BB_CHECK(afterCut.Size() == 0);

    // Something that is not an address table at all.
    const std::string junk = "this is not an address table";
    BB_CHECK(WriteFileAtomic(path, (const unsigned char*)junk.c_str(), junk.size()));
    CAddrMan afterJunk;
    BB_CHECK(!LoadPeersFile(path, afterJunk));
    BB_CHECK(afterJunk.Size() == 0);

    TestRemoveDir(dir);
    SetMockTime(0);
}
// fix checkpoint table
// trim shutdown sequence on shutdown
// reorder wallet key encryption under load
// tighten merkle branch build on 32-bit builds
// trim CBlockLocator serialization on shutdown
// guard block index lookup
// guard socket timeouts
// reorder orphan block handling in the RPC path
