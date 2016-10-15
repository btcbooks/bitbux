#include "harness.h"

#include "core_serialize.h"
#include "net_address.h"
#include "util_time.h"
#include "peer_addr_info.h"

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

// Entry whose "last seen" time lies offset seconds away from TEST_NOW.
CAddrInfo MakeInfo(int64 offset) {
    CAddress addr(MakeService(8, 1, 2, 3), NODE_LEDGER, (uint32)(TEST_NOW + offset));
    return CAddrInfo(addr, MakeService(8, 9, 9, 9));
}

}

BB_TEST(peer_addr_info_default_is_null) {
    CAddrInfo info;
    BB_CHECK(info.m_attempts == 0);
    BB_CHECK(info.m_lastTry == 0);
    BB_CHECK(info.m_lastSuccess == 0);
    BB_CHECK(info.RetryDelay() == ADDR_RETRY_BASE_SEC);
    BB_CHECK(!info.TriedRecently(1700000000LL));
}

BB_TEST(peer_addr_info_fresh_is_not_terrible) {
    CAddrInfo info = MakeInfo(0);
    BB_CHECK(!info.IsTerrible(TEST_NOW));

    // The clock used by the callers gives the same answer.
    SetMockTime(TEST_NOW);
    BB_CHECK(!info.IsTerrible(GetTime()));
    SetMockTime(0);
}

BB_TEST(peer_addr_info_terrible_age_boundary) {
    CAddrInfo atLimit = MakeInfo(-ADDR_MAX_AGE_SEC);
    BB_CHECK(!atLimit.IsTerrible(TEST_NOW));

    CAddrInfo beyond = MakeInfo(-ADDR_MAX_AGE_SEC - 1);
    BB_CHECK(beyond.IsTerrible(TEST_NOW));

    // The same entry ages into the limit as the clock moves.
    CAddrInfo fresh = MakeInfo(0);
    BB_CHECK(!fresh.IsTerrible(TEST_NOW + ADDR_MAX_AGE_SEC));
    BB_CHECK(fresh.IsTerrible(TEST_NOW + ADDR_MAX_AGE_SEC + 1));
}

BB_TEST(peer_addr_info_terrible_future_boundary) {
    CAddrInfo atLimit = MakeInfo(ADDR_MAX_FUTURE_SEC);
    BB_CHECK(!atLimit.IsTerrible(TEST_NOW));

    CAddrInfo beyond = MakeInfo(ADDR_MAX_FUTURE_SEC + 1);
    BB_CHECK(beyond.IsTerrible(TEST_NOW));
}

BB_TEST(peer_addr_info_terrible_attempt_boundary) {
    // Never connected: only the number of attempts counts.
    CAddrInfo info = MakeInfo(0);
    info.m_attempts = ADDR_MAX_FAILED_ATTEMPTS;
    BB_CHECK(!info.IsTerrible(TEST_NOW));
    info.m_attempts = ADDR_MAX_FAILED_ATTEMPTS + 1;
    BB_CHECK(info.IsTerrible(TEST_NOW));

    // A success within the horizon protects the entry.
    info.m_lastSuccess = TEST_NOW - ADDR_SUCCESS_HORIZON_SEC;
    BB_CHECK(!info.IsTerrible(TEST_NOW));
    info.m_lastSuccess = TEST_NOW - ADDR_SUCCESS_HORIZON_SEC - 1;
    BB_CHECK(info.IsTerrible(TEST_NOW));

    // An old success alone does no harm while attempts stay low.
    info.m_attempts = 0;
    BB_CHECK(!info.IsTerrible(TEST_NOW));
}

BB_TEST(peer_addr_info_retry_delay) {
    CAddrInfo info = MakeInfo(0);
    info.m_attempts = 0;
    BB_CHECK(info.RetryDelay() == ADDR_RETRY_BASE_SEC);
    info.m_attempts = 1;
    BB_CHECK(info.RetryDelay() == ADDR_RETRY_BASE_SEC);
    info.m_attempts = 2;
    BB_CHECK(info.RetryDelay() == 2 * ADDR_RETRY_BASE_SEC);

    // The delay stops growing at the cap.
    int32 capAttempts = (int32)(ADDR_RETRY_MAX_SEC / ADDR_RETRY_BASE_SEC);
    info.m_attempts = capAttempts - 1;
    BB_CHECK(info.RetryDelay() == ADDR_RETRY_MAX_SEC - ADDR_RETRY_BASE_SEC);
    info.m_attempts = capAttempts;
    BB_CHECK(info.RetryDelay() == ADDR_RETRY_MAX_SEC);
    info.m_attempts = 0x7fffffff;
    BB_CHECK(info.RetryDelay() == ADDR_RETRY_MAX_SEC);
}

BB_TEST(peer_addr_info_tried_recently) {
    CAddrInfo info = MakeInfo(0);
    BB_CHECK(!info.TriedRecently(TEST_NOW));

    info.m_attempts = 1;
    info.m_lastTry = TEST_NOW - ADDR_RETRY_BASE_SEC + 1;
    BB_CHECK(info.TriedRecently(TEST_NOW));
    info.m_lastTry = TEST_NOW - ADDR_RETRY_BASE_SEC;
    BB_CHECK(!info.TriedRecently(TEST_NOW));

    // More failures, longer wait.
    info.m_attempts = 3;
    BB_CHECK(info.TriedRecently(TEST_NOW));
    info.m_lastTry = TEST_NOW - 3 * ADDR_RETRY_BASE_SEC;
    BB_CHECK(!info.TriedRecently(TEST_NOW));
}

BB_TEST(peer_addr_info_serialize_round_trip) {
    CAddrInfo info = MakeInfo(-77);
    info.m_attempts = 4;
    info.m_lastTry = TEST_NOW - 10;
    info.m_lastSuccess = TEST_NOW - 5000;

    CDataStream s;
    s << info;
    BB_CHECK(s.Size() == ADDR_INFO_SERIALIZED_SIZE);

    CAddrInfo parsed;
    s >> parsed;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(parsed.m_addr.m_service == info.m_addr.m_service);
    BB_CHECK(parsed.m_addr.m_services == info.m_addr.m_services);
    BB_CHECK(parsed.m_addr.m_time == info.m_addr.m_time);
    BB_CHECK(parsed.m_source == info.m_source);
    BB_CHECK(parsed.m_attempts == info.m_attempts);
    BB_CHECK(parsed.m_lastTry == info.m_lastTry);
    BB_CHECK(parsed.m_lastSuccess == info.m_lastSuccess);
}

BB_TEST(peer_addr_info_serialize_truncated) {
    CAddrInfo info = MakeInfo(0);
    CDataStream full;
    full << info;
    ByteVec bytes = full.ToVector();
    BB_CHECK(bytes.size() == ADDR_INFO_SERIALIZED_SIZE);

    CDataStream cut;
    cut.Write(&bytes[0], bytes.size() - 1);
    CAddrInfo parsed;
    cut >> parsed;
    BB_CHECK(!cut.Good());
}
// trim Base58Check round trip
// clean up datadir path build
