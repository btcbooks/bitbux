#include "harness.h"

#include <string>
#include <vector>

#include "util_sync.h"
#include "app_threads.h"

namespace {

CCriticalSection g_testLock;
int g_testCounter = 0;

void* AddAmount(void* arg)
{
    int* amount = (int*)arg;
    CScopedLock lock(g_testLock);
    g_testCounter += *amount;
    return NULL;
}

int Counter()
{
    CScopedLock lock(g_testLock);
    return g_testCounter;
}

void ResetCounter()
{
    CScopedLock lock(g_testLock);
    g_testCounter = 0;
}

}

BB_TEST(app_threads_empty_registry)
{
    AppThreadJoinAll();
    BB_CHECK(AppThreadCount() == 0);
    std::vector<std::string> names;
    names.push_back("stale");
    AppThreadNames(names);
    BB_CHECK(names.empty());
    // Joining with nothing recorded does nothing.
    AppThreadJoinAll();
    BB_CHECK(AppThreadCount() == 0);
}

BB_TEST(app_threads_start_count_join)
{
    AppThreadJoinAll();
    ResetCounter();
    int one = 1;
    int ten = 10;
    int hundred = 100;
    BB_CHECK(AppThreadStart("first", AddAmount, &one));
    BB_CHECK(AppThreadCount() == 1);
    BB_CHECK(AppThreadStart("second", AddAmount, &ten));
    BB_CHECK(AppThreadStart("third", AddAmount, &hundred));
    BB_CHECK(AppThreadCount() == 3);

    std::vector<std::string> names;
    AppThreadNames(names);
    BB_CHECK(names.size() == 3);
    if (names.size() == 3) {
        BB_CHECK_EQUAL_STR(names[0], "first");
        BB_CHECK_EQUAL_STR(names[1], "second");
        BB_CHECK_EQUAL_STR(names[2], "third");
    }

    // A finished thread stays recorded until it is joined.
    AppThreadJoinAll();
    BB_CHECK(AppThreadCount() == 0);
    BB_CHECK(Counter() == 111);

    // The registry can be used again after a join.
    BB_CHECK(AppThreadStart("again", AddAmount, &one));
    BB_CHECK(AppThreadCount() == 1);
    AppThreadJoinAll();
    BB_CHECK(AppThreadCount() == 0);
    BB_CHECK(Counter() == 112);
}

BB_TEST(app_threads_rejects_bad_requests)
{
    AppThreadJoinAll();
    int one = 1;
    BB_CHECK(!AppThreadStart(NULL, AddAmount, &one));
    BB_CHECK(!AppThreadStart("", AddAmount, &one));
    BB_CHECK(!AppThreadStart("no entry", NULL, &one));
    BB_CHECK(AppThreadCount() == 0);
}

BB_TEST(app_threads_registry_limit)
{
    AppThreadJoinAll();
    ResetCounter();
    int one = 1;
    unsigned int started = 0;
    for (unsigned int i = 0; i < APP_MAX_THREADS; ++i) {
        if (AppThreadStart("filler", AddAmount, &one)) {
            ++started;
        }
    }
    BB_CHECK(started == APP_MAX_THREADS);
    BB_CHECK(AppThreadCount() == APP_MAX_THREADS);
    // The registry is full now.
    BB_CHECK(!AppThreadStart("one too many", AddAmount, &one));
    BB_CHECK(AppThreadCount() == APP_MAX_THREADS);

    AppThreadJoinAll();
    BB_CHECK(AppThreadCount() == 0);
    BB_CHECK(Counter() == (int)started);
}
// harden Base58Check round trip
// optimize ban score accounting
// simplify RPC error codes
// rework addr relay
// fix miner policy check on 32-bit builds
// optimize checkqueue batching during reindex
// clarify signal handlers
// relax script cache
