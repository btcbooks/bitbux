#include "harness.h"

#include <signal.h>
#include <string.h>

#include "util_signal.h"
#include "util_sync.h"
#include "util_time.h"

namespace {

const int WORKER_COUNT = 4;
const int INCREMENTS_PER_WORKER = 10000;
const int LONG_WAIT_MS = 5000;

// Shared between a test and the threads it starts.
class CSyncFixture {
public:
    CSyncFixture();

    CCriticalSection m_cs;
    CCondition m_cond;
    int m_counter;
    bool m_flag;
    bool m_tryResult;
};

CSyncFixture::CSyncFixture() : m_cs(), m_cond(), m_counter(0), m_flag(false), m_tryResult(false) {
}

// Records whether the section could be taken without waiting.
void* TryEnterWorker(void* arg) {
    CSyncFixture* fixture = (CSyncFixture*)arg;
    fixture->m_tryResult = fixture->m_cs.TryEnter();
    if (fixture->m_tryResult) {
        fixture->m_cs.Leave();
    }
    return NULL;
}

void* CountingWorker(void* arg) {
    CSyncFixture* fixture = (CSyncFixture*)arg;
    for (int i = 0; i < INCREMENTS_PER_WORKER; ++i) {
        CScopedLock lock(fixture->m_cs);
        ++fixture->m_counter;
    }
    return NULL;
}

void* SignalWorker(void* arg) {
    CSyncFixture* fixture = (CSyncFixture*)arg;
    CScopedLock lock(fixture->m_cs);
    fixture->m_flag = true;
    fixture->m_cond.Signal();
    return NULL;
}

// Waits for the flag, then counts itself as woken.
void* WaitingWorker(void* arg) {
    CSyncFixture* fixture = (CSyncFixture*)arg;
    CScopedLock lock(fixture->m_cs);
    while (!fixture->m_flag) {
        if (!fixture->m_cond.TimedWait(fixture->m_cs, LONG_WAIT_MS)) {
            return NULL;
        }
    }
    ++fixture->m_counter;
    return NULL;
}

bool RunTryEnter(CSyncFixture& fixture) {
    pthread_t handle;
    fixture.m_tryResult = false;
    if (!ThreadStart(TryEnterWorker, &fixture, &handle)) {
        return false;
    }
    ThreadJoin(handle);
    return fixture.m_tryResult;
}

// Keeps the dispositions of the signals the tests touch and puts them back.
class CSignalGuard {
public:
    CSignalGuard();
    ~CSignalGuard();

private:
    struct sigaction m_term;
    struct sigaction m_int;
    struct sigaction m_hup;
    struct sigaction m_pipe;
};

CSignalGuard::CSignalGuard() {
    memset(&m_term, 0, sizeof(m_term));
    memset(&m_int, 0, sizeof(m_int));
    memset(&m_hup, 0, sizeof(m_hup));
    memset(&m_pipe, 0, sizeof(m_pipe));
    sigaction(SIGTERM, NULL, &m_term);
    sigaction(SIGINT, NULL, &m_int);
    sigaction(SIGHUP, NULL, &m_hup);
    sigaction(SIGPIPE, NULL, &m_pipe);
}

CSignalGuard::~CSignalGuard() {
    sigaction(SIGTERM, &m_term, NULL);
    sigaction(SIGINT, &m_int, NULL);
    sigaction(SIGHUP, &m_hup, NULL);
    sigaction(SIGPIPE, &m_pipe, NULL);
}

} // namespace

BB_TEST(util_sync_critical_section_is_recursive) {
    CCriticalSection cs;
    cs.Enter();
    cs.Enter();
    BB_CHECK(cs.TryEnter());
    BB_CHECK(cs.Native() != NULL);
    cs.Leave();
    cs.Leave();
    cs.Leave();
    // Fully released: it can be taken again.
    BB_CHECK(cs.TryEnter());
    cs.Leave();
}

BB_TEST(util_sync_try_enter_from_other_thread) {
    CSyncFixture fixture;
    BB_CHECK(RunTryEnter(fixture));

    fixture.m_cs.Enter();
    BB_CHECK(!RunTryEnter(fixture));
    // Entered twice, left once: still held.
    fixture.m_cs.Enter();
    fixture.m_cs.Leave();
    BB_CHECK(!RunTryEnter(fixture));
    fixture.m_cs.Leave();
    BB_CHECK(RunTryEnter(fixture));
}

BB_TEST(util_sync_scoped_lock_releases) {
    CSyncFixture fixture;
    {
        CScopedLock lock(fixture.m_cs);
        BB_CHECK(!RunTryEnter(fixture));
        {
            CScopedLock inner(fixture.m_cs);
            BB_CHECK(!RunTryEnter(fixture));
        }
        BB_CHECK(!RunTryEnter(fixture));
    }
    BB_CHECK(RunTryEnter(fixture));
}

BB_TEST(util_sync_lock_protects_counter) {
    CSyncFixture fixture;
    pthread_t handles[WORKER_COUNT];
    bool started[WORKER_COUNT];
    for (int i = 0; i < WORKER_COUNT; ++i) {
        started[i] = ThreadStart(CountingWorker, &fixture, &handles[i]);
        BB_CHECK(started[i]);
    }
    for (int i = 0; i < WORKER_COUNT; ++i) {
        if (started[i]) {
            BB_CHECK(ThreadJoin(handles[i]));
        }
    }
    BB_CHECK(fixture.m_counter == WORKER_COUNT * INCREMENTS_PER_WORKER);
}

BB_TEST(util_sync_timed_wait_expires) {
    CCriticalSection cs;
    CCondition cond;
    long long before = GetTimeMillis();
    cs.Enter();
    // Nobody signals. A wakeup without a signal is permitted, so wait again
    // until the timeout is reported.
    bool expired = false;
    for (int attempt = 0; attempt < 100 && !expired; ++attempt) {
        expired = !cond.TimedWait(cs, 30);
    }
    cs.Leave();
    BB_CHECK(expired);
    BB_CHECK(GetTimeMillis() - before >= 20);

    // A zero or negative timeout expires as well.
    cs.Enter();
    expired = false;
    for (int attempt = 0; attempt < 100 && !expired; ++attempt) {
        expired = !cond.TimedWait(cs, 0);
    }
    BB_CHECK(expired);
    expired = false;
    for (int attempt = 0; attempt < 100 && !expired; ++attempt) {
        expired = !cond.TimedWait(cs, -1);
    }
    BB_CHECK(expired);
    cs.Leave();
}

BB_TEST(util_sync_condition_signal) {
    CSyncFixture fixture;
    pthread_t handle;
    fixture.m_cs.Enter();
    bool started = ThreadStart(SignalWorker, &fixture, &handle);
    BB_CHECK(started);
    // The worker cannot set the flag before the wait releases the section.
    while (started && !fixture.m_flag) {
        if (!fixture.m_cond.TimedWait(fixture.m_cs, LONG_WAIT_MS)) {
            break;
        }
    }
    BB_CHECK(fixture.m_flag);
    fixture.m_cs.Leave();
    if (started) {
        BB_CHECK(ThreadJoin(handle));
    }
}

BB_TEST(util_sync_condition_broadcast) {
    CSyncFixture fixture;
    pthread_t handles[WORKER_COUNT];
    bool started[WORKER_COUNT];
    for (int i = 0; i < WORKER_COUNT; ++i) {
        started[i] = ThreadStart(WaitingWorker, &fixture, &handles[i]);
        BB_CHECK(started[i]);
    }
    // Waiters that arrive late see the flag and do not wait at all, so no
    // wakeup can be lost.
    fixture.m_cs.Enter();
    fixture.m_flag = true;
    fixture.m_cond.Broadcast();
    fixture.m_cs.Leave();
    for (int i = 0; i < WORKER_COUNT; ++i) {
        if (started[i]) {
            BB_CHECK(ThreadJoin(handles[i]));
        }
    }
    BB_CHECK(fixture.m_counter == WORKER_COUNT);
}

BB_TEST(util_sync_thread_start_rejects_null) {
    pthread_t handle;
    BB_CHECK(!ThreadStart(NULL, NULL, &handle));
    BB_CHECK(!ThreadStart(TryEnterWorker, NULL, NULL));
}

BB_TEST(util_sync_shutdown_flag) {
    ResetShutdown();
    BB_CHECK(!ShutdownRequested());
    RequestShutdown();
    BB_CHECK(ShutdownRequested());
    // Asking twice changes nothing.
    RequestShutdown();
    BB_CHECK(ShutdownRequested());
    ResetShutdown();
    BB_CHECK(!ShutdownRequested());
}

BB_TEST(util_sync_signal_handlers_set_flags) {
    CSignalGuard guard;
    ResetShutdown();
    // Drop a reopen request left by anything that ran earlier.
    TakeReopenRequest();
    BB_CHECK(InstallSignalHandlers());

    BB_CHECK(!TakeReopenRequest());
    raise(SIGHUP);
    BB_CHECK(!ShutdownRequested());
    BB_CHECK(TakeReopenRequest());
    // Reported once per signal.
    BB_CHECK(!TakeReopenRequest());

    raise(SIGTERM);
    BB_CHECK(ShutdownRequested());
    ResetShutdown();
    raise(SIGINT);
    BB_CHECK(ShutdownRequested());
    ResetShutdown();

    // An ignored signal neither ends the process nor sets a flag.
    raise(SIGPIPE);
    BB_CHECK(!ShutdownRequested());
    BB_CHECK(!TakeReopenRequest());
}
// drop Berkeley DB cursor scope on shutdown
