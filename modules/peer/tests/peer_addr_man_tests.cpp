#include "harness.h"

#include <set>
#include <vector>

#include "core_chain_params.h"
#include "net_address.h"
#include "util_time.h"
#include "peer_addr_info.h"
#include "peer_addr_man.h"

namespace {

const int64 TEST_NOW = 1700000000LL;
const uint16 TEST_PORT = 7813;

// Last octets are kept away from 0 and 255 so that every address is an
// ordinary host address.
const unsigned int HOSTS_PER_SUBNET = 200;

CService MakeService(unsigned char a, unsigned char b, unsigned char c, unsigned char d,
                     uint16 port) {
    unsigned char ip[NET_IPV4_SIZE];
    ip[0] = a;
    ip[1] = b;
    ip[2] = c;
    ip[3] = d;
    return CService(ip, port);
}

// The i-th public test address, all inside 8.1.0.0/16.
CService PublicService(unsigned int i) {
    return MakeService(8, 1, (unsigned char)(i / HOSTS_PER_SUBNET),
                       (unsigned char)(1 + i % HOSTS_PER_SUBNET), TEST_PORT);
}

CAddress PublicAddress(unsigned int i, int64 time) {
    return CAddress(PublicService(i), NODE_LEDGER, (uint32)time);
}

CService Source() {
    return MakeService(8, 200, 1, 1, TEST_PORT);
}

}

BB_TEST(peer_addr_man_add_and_duplicates) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    CAddrMan table;
    BB_CHECK(table.Size() == 0);
    BB_CHECK(table.MaxEntries() == ADDRMAN_MAX_ENTRIES);

    BB_CHECK(table.Add(PublicAddress(0, TEST_NOW), Source()));
    BB_CHECK(table.Size() == 1);
    BB_CHECK(!table.Add(PublicAddress(0, TEST_NOW), Source()));
    BB_CHECK(table.Size() == 1);

    // Same host, other port: a different endpoint.
    CAddress otherPort(MakeService(8, 1, 0, 1, 9000), NODE_LEDGER, (uint32)TEST_NOW);
    BB_CHECK(table.Add(otherPort, Source()));
    BB_CHECK(table.Size() == 2);

    CAddrInfo info;
    BB_CHECK(table.Lookup(PublicService(0), info));
    BB_CHECK(info.m_source == Source());
    BB_CHECK(info.m_attempts == 0);
    BB_CHECK(!table.Lookup(PublicService(1), info));

    table.Clear();
    BB_CHECK(table.Size() == 0);
    SetMockTime(0);
}

BB_TEST(peer_addr_man_rejects_unusable) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    CAddrMan table;

    // Null endpoint and port zero.
    BB_CHECK(!table.Add(CAddress(CService(), NODE_LEDGER, (uint32)TEST_NOW), Source()));
    BB_CHECK(!table.Add(CAddress(MakeService(8, 1, 2, 3, 0), NODE_LEDGER, (uint32)TEST_NOW),
                        Source()));
    BB_CHECK(!table.AddConfigured(CService()));

    // Loopback and private ranges are not gossiped on the public network.
    CAddress loopback(MakeService(127, 0, 0, 1, TEST_PORT), NODE_LEDGER, (uint32)TEST_NOW);
    CAddress privateNet(MakeService(192, 168, 1, 10, TEST_PORT), NODE_LEDGER, (uint32)TEST_NOW);
    BB_CHECK(!table.Add(loopback, Source()));
    BB_CHECK(!table.Add(privateNet, Source()));

    // Stale and future times.
    BB_CHECK(!table.Add(PublicAddress(1, TEST_NOW - ADDR_MAX_AGE_SEC - 1), Source()));
    BB_CHECK(!table.Add(PublicAddress(2, TEST_NOW + ADDR_MAX_FUTURE_SEC + 1), Source()));
    BB_CHECK(table.Size() == 0);

    // The boundaries themselves are accepted.
    BB_CHECK(table.Add(PublicAddress(1, TEST_NOW - ADDR_MAX_AGE_SEC), Source()));
    BB_CHECK(table.Add(PublicAddress(2, TEST_NOW + ADDR_MAX_FUTURE_SEC), Source()));
    BB_CHECK(table.Size() == 2);
    SetMockTime(0);
}

BB_TEST(peer_addr_man_local_addresses_when_allowed) {
    SetMockTime(TEST_NOW);
    CAddress loopback(MakeService(127, 0, 0, 1, TEST_PORT), NODE_LEDGER, (uint32)TEST_NOW);

    // The operator may name any address.
    SelectParams(NETWORK_MAIN);
    CAddrMan configured;
    BB_CHECK(configured.AddConfigured(loopback.m_service));
    BB_CHECK(!configured.AddConfigured(loopback.m_service));
    BB_CHECK(configured.Size() == 1);
    CAddrInfo info;
    BB_CHECK(configured.Lookup(loopback.m_service, info));
    BB_CHECK(info.m_addr.m_time == (uint32)TEST_NOW);
    BB_CHECK(info.m_source.IsNull());

    // The regression network runs on local addresses.
    SelectParams(NETWORK_REGNET);
    CAddrMan regnet;
    BB_CHECK(regnet.Add(loopback, Source()));
    BB_CHECK(regnet.Size() == 1);
    SelectParams(NETWORK_MAIN);
    SetMockTime(0);
}

BB_TEST(peer_addr_man_refreshes_time) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    CAddrMan table;
    BB_CHECK(table.Add(PublicAddress(0, TEST_NOW - 1000), Source()));

    CAddrInfo info;
    BB_CHECK(!table.Add(PublicAddress(0, TEST_NOW - 10), Source()));
    BB_CHECK(table.Lookup(PublicService(0), info));
    BB_CHECK(info.m_addr.m_time == (uint32)(TEST_NOW - 10));

    // An older sighting does not move the time back.
    BB_CHECK(!table.Add(PublicAddress(0, TEST_NOW - 500), Source()));
    BB_CHECK(table.Lookup(PublicService(0), info));
    BB_CHECK(info.m_addr.m_time == (uint32)(TEST_NOW - 10));

    // A time far in the future is not believed.
    BB_CHECK(!table.Add(PublicAddress(0, TEST_NOW + ADDR_MAX_FUTURE_SEC + 1), Source()));
    BB_CHECK(table.Lookup(PublicService(0), info));
    BB_CHECK(info.m_addr.m_time == (uint32)(TEST_NOW - 10));
    BB_CHECK(table.Size() == 1);
    SetMockTime(0);
}

BB_TEST(peer_addr_man_good_and_attempt) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    CAddrMan table;
    BB_CHECK(table.Add(PublicAddress(0, TEST_NOW - 1000), Source()));

    table.Attempt(PublicService(0));
    SetMockTime(TEST_NOW + 5);
    table.Attempt(PublicService(0));
    CAddrInfo info;
    BB_CHECK(table.Lookup(PublicService(0), info));
    BB_CHECK(info.m_attempts == 2);
    BB_CHECK(info.m_lastTry == TEST_NOW + 5);
    BB_CHECK(info.m_lastSuccess == 0);

    SetMockTime(TEST_NOW + 9);
    table.Good(PublicService(0));
    BB_CHECK(table.Lookup(PublicService(0), info));
    BB_CHECK(info.m_attempts == 0);
    BB_CHECK(info.m_lastSuccess == TEST_NOW + 9);
    BB_CHECK(info.m_addr.m_time == (uint32)(TEST_NOW + 9));
    BB_CHECK(info.m_lastTry == TEST_NOW + 5);

    // Unknown addresses are not created by a report about them.
    table.Good(PublicService(7));
    table.Attempt(PublicService(7));
    BB_CHECK(table.Size() == 1);
    BB_CHECK(!table.Lookup(PublicService(7), info));
    SetMockTime(0);
}

BB_TEST(peer_addr_man_select_exclusions) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    CAddrMan table;
    std::set<CService> nobody;
    std::set<uint32> noGroups;
    CAddress choice;

    BB_CHECK(!table.Select(nobody, noGroups, choice));

    BB_CHECK(table.Add(PublicAddress(0, TEST_NOW), Source()));
    BB_CHECK(table.Select(nobody, noGroups, choice));
    BB_CHECK(choice.m_service == PublicService(0));

    // Already connected.
    std::set<CService> connected;
    connected.insert(PublicService(0));
    BB_CHECK(!table.Select(connected, noGroups, choice));

    // Its address group already has an outgoing connection.
    std::set<uint32> groups;
    groups.insert(PublicService(0).GetGroup());
    BB_CHECK(!table.Select(nobody, groups, choice));

    // Tried a moment ago: one failed attempt blocks for the base delay.
    table.Attempt(PublicService(0));
    BB_CHECK(!table.Select(nobody, noGroups, choice));
    SetMockTime(TEST_NOW + ADDR_RETRY_BASE_SEC - 1);
    BB_CHECK(!table.Select(nobody, noGroups, choice));
    SetMockTime(TEST_NOW + ADDR_RETRY_BASE_SEC);
    BB_CHECK(table.Select(nobody, noGroups, choice));
    BB_CHECK(choice.m_service == PublicService(0));
    SetMockTime(0);
}

BB_TEST(peer_addr_man_select_skips_terrible) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    CAddrMan table;
    std::set<CService> nobody;
    std::set<uint32> noGroups;
    CAddress choice;

    BB_CHECK(table.Add(PublicAddress(0, TEST_NOW), Source()));
    for (int i = 0; i <= ADDR_MAX_FAILED_ATTEMPTS; i++) {
        table.Attempt(PublicService(0));
    }
    // Long after the last attempt the entry is still not offered, because
    // it failed too often.
    SetMockTime(TEST_NOW + ADDR_RETRY_MAX_SEC + 1);
    BB_CHECK(!table.Select(nobody, noGroups, choice));

    // A success makes it usable again.
    table.Good(PublicService(0));
    BB_CHECK(table.Select(nobody, noGroups, choice));
    SetMockTime(0);
}

BB_TEST(peer_addr_man_select_prefers_fewer_attempts) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    CAddrMan table;
    std::set<CService> nobody;
    std::set<uint32> noGroups;

    BB_CHECK(table.Add(PublicAddress(0, TEST_NOW), Source()));
    BB_CHECK(table.Add(PublicAddress(1, TEST_NOW), Source()));
    BB_CHECK(table.Add(PublicAddress(2, TEST_NOW), Source()));
    table.Attempt(PublicService(0));
    table.Attempt(PublicService(0));
    table.Attempt(PublicService(1));

    // Past every retry delay all three are candidates; the untried one
    // must win every time.
    SetMockTime(TEST_NOW + ADDR_RETRY_MAX_SEC);
    for (int round = 0; round < 25; round++) {
        CAddress choice;
        BB_CHECK(table.Select(nobody, noGroups, choice));
        BB_CHECK(choice.m_service == PublicService(2));
    }

    // Without it the one with a single failure is next.
    std::set<CService> connected;
    connected.insert(PublicService(2));
    for (int round = 0; round < 25; round++) {
        CAddress choice;
        BB_CHECK(table.Select(connected, noGroups, choice));
        BB_CHECK(choice.m_service == PublicService(1));
    }
    SetMockTime(0);
}

BB_TEST(peer_addr_man_select_among_equals) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    CAddrMan table;
    std::set<CService> nobody;
    std::set<uint32> noGroups;
    const unsigned int count = 8;
    for (unsigned int i = 0; i < count; i++) {
        BB_CHECK(table.Add(PublicAddress(i, TEST_NOW), Source()));
    }
    for (int round = 0; round < 50; round++) {
        CAddress choice;
        BB_CHECK(table.Select(nobody, noGroups, choice));
        bool member = false;
        for (unsigned int i = 0; i < count; i++) {
            if (choice.m_service == PublicService(i)) {
                member = true;
            }
        }
        BB_CHECK(member);
    }
    SetMockTime(0);
}

BB_TEST(peer_addr_man_get_addresses_bounds) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    CAddrMan table;
    std::vector<CAddress> out;

    table.GetAddresses(out, 1000);
    BB_CHECK(out.empty());

    // A single entry is still given out: the share is rounded up.
    BB_CHECK(table.Add(PublicAddress(0, TEST_NOW), Source()));
    table.GetAddresses(out, 1000);
    BB_CHECK(out.size() == 1);
    table.GetAddresses(out, 0);
    BB_CHECK(out.empty());

    for (unsigned int i = 1; i < 100; i++) {
        BB_CHECK(table.Add(PublicAddress(i, TEST_NOW), Source()));
    }
    BB_CHECK(table.Size() == 100);
    table.GetAddresses(out, 1000);
    BB_CHECK(out.size() == ADDRMAN_SHARE_PERCENT);

    // No address twice, and every one comes from the table.
    std::set<CService> seen;
    for (size_t i = 0; i < out.size(); i++) {
        CAddrInfo info;
        BB_CHECK(table.Lookup(out[i].m_service, info));
        BB_CHECK(seen.insert(out[i].m_service).second);
    }

    table.GetAddresses(out, 10);
    BB_CHECK(out.size() == 10);

    // 101 entries: 23.23 rounds up to 24.
    BB_CHECK(table.Add(PublicAddress(100, TEST_NOW), Source()));
    table.GetAddresses(out, 1000);
    BB_CHECK(out.size() == ADDRMAN_SHARE_PERCENT + 1);
    SetMockTime(0);
}

BB_TEST(peer_addr_man_evicts_oldest_when_full) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    const unsigned int capacity = 5;
    CAddrMan table(capacity);
    BB_CHECK(table.MaxEntries() == capacity);

    // Entry i was seen 100 seconds later than entry i - 1.
    for (unsigned int i = 0; i < capacity; i++) {
        BB_CHECK(table.Add(PublicAddress(i, TEST_NOW - 500 + 100 * (int64)i), Source()));
    }
    BB_CHECK(table.Size() == capacity);

    BB_CHECK(table.Add(PublicAddress(capacity, TEST_NOW), Source()));
    BB_CHECK(table.Size() == capacity);
    CAddrInfo info;
    BB_CHECK(!table.Lookup(PublicService(0), info));
    BB_CHECK(table.Lookup(PublicService(1), info));
    BB_CHECK(table.Lookup(PublicService(capacity), info));

    // The bound holds no matter how many addresses arrive.
    for (unsigned int i = 10; i < 60; i++) {
        table.Add(PublicAddress(i, TEST_NOW), Source());
        BB_CHECK(table.Size() <= capacity);
    }
    BB_CHECK(table.Size() == capacity);
    SetMockTime(0);
}

BB_TEST(peer_addr_man_evicts_terrible_first) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    CAddrMan table(3);
    BB_CHECK(table.Add(PublicAddress(0, TEST_NOW - 10), Source()));
    BB_CHECK(table.Add(PublicAddress(1, TEST_NOW - 20), Source()));
    BB_CHECK(table.Add(PublicAddress(2, TEST_NOW - 5), Source()));

    // The most recently seen entry becomes terrible through failures.
    for (int i = 0; i <= ADDR_MAX_FAILED_ATTEMPTS; i++) {
        table.Attempt(PublicService(2));
    }

    BB_CHECK(table.Add(PublicAddress(3, TEST_NOW), Source()));
    BB_CHECK(table.Size() == 3);
    CAddrInfo info;
    BB_CHECK(!table.Lookup(PublicService(2), info));
    BB_CHECK(table.Lookup(PublicService(0), info));
    BB_CHECK(table.Lookup(PublicService(1), info));
    BB_CHECK(table.Lookup(PublicService(3), info));
    SetMockTime(0);
}

BB_TEST(peer_addr_man_load_and_entries) {
    SelectParams(NETWORK_MAIN);
    SetMockTime(TEST_NOW);
    std::vector<CAddrInfo> saved;
    for (unsigned int i = 0; i < 6; i++) {
        CAddrInfo info(PublicAddress(i, TEST_NOW - i), Source());
        info.m_attempts = (int32)i;
        saved.push_back(info);
    }
    // Unusable records of a damaged file are skipped.
    saved.push_back(CAddrInfo());
    CAddrInfo negative(PublicAddress(50, TEST_NOW), Source());
    negative.m_attempts = -1;
    saved.push_back(negative);
    // A repeated endpoint is taken once.
    saved.push_back(saved[0]);

    CAddrMan table;
    BB_CHECK(table.Load(saved) == 6);
    BB_CHECK(table.Size() == 6);

    std::vector<CAddrInfo> entries;
    table.GetEntries(entries);
    BB_CHECK(entries.size() == 6);
    for (size_t i = 0; i < entries.size(); i++) {
        CAddrInfo info;
        BB_CHECK(table.Lookup(entries[i].m_addr.m_service, info));
        BB_CHECK(info.m_attempts == entries[i].m_attempts);
    }

    // Loading respects the bound of the table.
    CAddrMan small(4);
    BB_CHECK(small.Load(saved) == 4);
    BB_CHECK(small.Size() == 4);
    SetMockTime(0);
}
// split amount formatting under load
// rename amount formatting
// guard compact block fill
// reorder addr relay for older peers
// rework coinbase split
