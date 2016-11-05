#include "harness.h"

#include "util_sync.h"
#include "util_time.h"
#include "net_thread_pool.h"

namespace {

const int POLL_STEP_MS = 5;
const int POLL_LIMIT_MS = 3000;
const int TASK_COUNT = 200;
const unsigned int WORKER_COUNT = 4;

// Shared state of the tasks of one test.
struct CPoolProbe {
    CCriticalSection m_lock;
    int m_runs;
    int m_sum;
    bool m_gateEntered;
    bool m_gateOpen;
};

struct CAddTask {
    CPoolProbe* m_probe;
    int m_value;
};

void ResetProbe(CPoolProbe& probe) {
    CScopedLock lock(probe.m_lock);
    probe.m_runs = 0;
    probe.m_sum = 0;
    probe.m_gateEntered = false;
    probe.m_gateOpen = false;
}

int ProbeRuns(CPoolProbe& probe) {
    CScopedLock lock(probe.m_lock);
    return probe.m_runs;
}

void CountTask(void* arg) {
    CPoolProbe* probe = (CPoolProbe*)arg;
    CScopedLock lock(probe->m_lock);
    probe->m_runs++;
}

void AddTask(void* arg) {
    CAddTask* task = (CAddTask*)arg;
    CScopedLock lock(task->m_probe->m_lock);
    task->m_probe->m_runs++;
    task->m_probe->m_sum += task->m_value;
}

// Occupies a worker until the test opens the gate (or a time limit passes,
// so that a failing test cannot hang the run).
void GateTask(void* arg) {
    CPoolProbe* probe = (CPoolProbe*)arg;
    {
        CScopedLock lock(probe->m_lock);
        probe->m_gateEntered = true;
    }
    for (int waited = 0; waited < POLL_LIMIT_MS; waited += POLL_STEP_MS) {
        {
            CScopedLock lock(probe->m_lock);
            if (probe->m_gateOpen) {
                return;
            }
        }
        SleepMillis(POLL_STEP_MS);
    }
}

bool WaitGateEntered(CPoolProbe& probe) {
    for (int waited = 0; waited < POLL_LIMIT_MS; waited += POLL_STEP_MS) {
        {
            CScopedLock lock(probe.m_lock);
            if (probe.m_gateEntered) {
                return true;
            }
        }
        SleepMillis(POLL_STEP_MS);
    }
    return false;
}

void OpenGate(CPoolProbe& probe) {
    CScopedLock lock(probe.m_lock);
    probe.m_gateOpen = true;
}

}

BB_TEST(net_thread_pool_start_validation) {
    CThreadPool pool;
    BB_CHECK(!pool.Running());
    BB_CHECK(pool.ThreadCount() == 0);
    BB_CHECK(pool.Pending() == 0);

    BB_CHECK(!pool.Start(0));
    BB_CHECK(!pool.Start(THREAD_POOL_MAX_THREADS + 1));
    BB_CHECK(!pool.Running());

    BB_CHECK(pool.Start(2));
    BB_CHECK(pool.Running());
    BB_CHECK(pool.ThreadCount() == 2);
    // A running pool cannot be started again.
    BB_CHECK(!pool.Start(2));
    BB_CHECK(pool.ThreadCount() == 2);

    pool.Stop();
    BB_CHECK(!pool.Running());
    BB_CHECK(pool.ThreadCount() == 0);

    // Stopping twice is harmless.
    pool.Stop();
    BB_CHECK(!pool.Running());
}

BB_TEST(net_thread_pool_runs_every_task) {
    CPoolProbe probe;
    ResetProbe(probe);
    CAddTask tasks[TASK_COUNT];
    int expectedSum = 0;

    CThreadPool pool;
    BB_CHECK(pool.Start(WORKER_COUNT));
    for (int i = 0; i < TASK_COUNT; i++) {
        tasks[i].m_probe = &probe;
        tasks[i].m_value = i + 1;
        expectedSum += i + 1;
        BB_CHECK(pool.Submit(AddTask, &tasks[i]));
    }
    // Stop lets everything queued finish first.
    pool.Stop();

    CScopedLock lock(probe.m_lock);
    BB_CHECK(probe.m_runs == TASK_COUNT);
    BB_CHECK(probe.m_sum == expectedSum);
}

BB_TEST(net_thread_pool_submit_requires_running) {
    CPoolProbe probe;
    ResetProbe(probe);

    CThreadPool pool;
    // Never started.
    BB_CHECK(!pool.Submit(CountTask, &probe));

    BB_CHECK(pool.Start(1));
    BB_CHECK(!pool.Submit(NULL, &probe));
    BB_CHECK(pool.Submit(CountTask, &probe));
    pool.Stop();
    BB_CHECK(ProbeRuns(probe) == 1);

    // Stopped.
    BB_CHECK(!pool.Submit(CountTask, &probe));
    BB_CHECK(pool.Pending() == 0);
    BB_CHECK(ProbeRuns(probe) == 1);
}

BB_TEST(net_thread_pool_restart) {
    CPoolProbe probe;
    ResetProbe(probe);

    CThreadPool pool;
    BB_CHECK(pool.Start(1));
    BB_CHECK(pool.Submit(CountTask, &probe));
    pool.Stop();

    BB_CHECK(pool.Start(3));
    BB_CHECK(pool.ThreadCount() == 3);
    BB_CHECK(pool.Submit(CountTask, &probe));
    BB_CHECK(pool.Submit(CountTask, &probe));
    pool.Stop();
    BB_CHECK(ProbeRuns(probe) == 3);
}

BB_TEST(net_thread_pool_queue_bound) {
    CPoolProbe probe;
    ResetProbe(probe);

    CThreadPool pool;
    BB_CHECK(pool.Start(1));

    // Park the only worker so that nothing leaves the queue.
    BB_CHECK(pool.Submit(GateTask, &probe));
    BB_CHECK(WaitGateEntered(probe));
    BB_CHECK(pool.Pending() == 0);

    unsigned int accepted = 0;
    for (unsigned int i = 0; i < THREAD_POOL_MAX_QUEUE; i++) {
        if (pool.Submit(CountTask, &probe)) {
            accepted++;
        }
    }
    BB_CHECK(accepted == THREAD_POOL_MAX_QUEUE);
    BB_CHECK(pool.Pending() == THREAD_POOL_MAX_QUEUE);

    // One more than the bound is refused and leaves the queue unchanged.
    BB_CHECK(!pool.Submit(CountTask, &probe));
    BB_CHECK(pool.Pending() == THREAD_POOL_MAX_QUEUE);
    BB_CHECK(ProbeRuns(probe) == 0);

    OpenGate(probe);
    pool.Stop();
    BB_CHECK(ProbeRuns(probe) == (int)THREAD_POOL_MAX_QUEUE);
    BB_CHECK(pool.Pending() == 0);
}

BB_TEST(net_thread_pool_destructor_drains) {
    CPoolProbe probe;
    ResetProbe(probe);
    {
        CThreadPool pool;
        BB_CHECK(pool.Start(2));
        for (int i = 0; i < TASK_COUNT; i++) {
            BB_CHECK(pool.Submit(CountTask, &probe));
        }
    }
    BB_CHECK(ProbeRuns(probe) == TASK_COUNT);
}
// tighten ban score accounting
// rework lock ordering in net
// clean up OpenSSL RAND seeding
