#include "net_thread_pool.h"

#include "util_log.h"

CThreadPool::CThreadPool() : m_running(false), m_stopping(false) {
}

CThreadPool::~CThreadPool() {
    Stop();
}

bool CThreadPool::Start(unsigned int threads) {
    if (threads == 0 || threads > THREAD_POOL_MAX_THREADS) {
        return LogError("pool: invalid worker count %u", threads);
    }

    bool failed = false;
    m_lock.Enter();
    if (m_running) {
        m_lock.Leave();
        return LogError("pool: already running");
    }
    m_running = true;
    m_stopping = false;
    // Workers that come up early block on m_lock until the set is complete.
    for (unsigned int i = 0; i < threads; i++) {
        pthread_t handle;
        if (!ThreadStart(&CThreadPool::WorkerEntry, this, &handle)) {
            failed = true;
            break;
        }
        m_threads.push_back(handle);
    }
    m_lock.Leave();

    if (failed) {
        LogError("pool: cannot start worker threads");
        Stop();
        return false;
    }
    return true;
}

void CThreadPool::Stop() {
    std::vector<pthread_t> workers;
    m_lock.Enter();
    if (!m_running || m_stopping) {
        m_lock.Leave();
        return;
    }
    m_stopping = true;
    workers = m_threads;
    m_lock.Leave();

    // Workers drain the queue before they leave; join without the lock so
    // that they can take it.
    m_wake.Broadcast();
    for (size_t i = 0; i < workers.size(); i++) {
        ThreadJoin(workers[i]);
    }

    m_lock.Enter();
    m_threads.clear();
    m_queue.clear();
    m_running = false;
    m_stopping = false;
    m_lock.Leave();
}

bool CThreadPool::Running() const {
    return m_running && !m_stopping;
}

bool CThreadPool::Submit(PoolTask task, void* arg) {
    if (task == NULL) {
        return LogError("pool: null task submitted");
    }
    m_lock.Enter();
    if (!m_running || m_stopping) {
        m_lock.Leave();
        return LogError("pool: task submitted to a stopped pool");
    }
    if (m_queue.size() >= THREAD_POOL_MAX_QUEUE) {
        m_lock.Leave();
        return LogError("pool: task queue full");
    }
    CTaskItem item;
    item.m_task = task;
    item.m_arg = arg;
    m_queue.push_back(item);
    m_lock.Leave();

    m_wake.Signal();
    return true;
}

unsigned int CThreadPool::Pending() {
    CScopedLock lock(m_lock);
    return (unsigned int)m_queue.size();
}

unsigned int CThreadPool::ThreadCount() const {
    return (unsigned int)m_threads.size();
}

void* CThreadPool::WorkerEntry(void* self) {
    CThreadPool* pool = (CThreadPool*)self;
    if (pool != NULL) {
        pool->WorkerLoop();
    }
    return NULL;
}

void CThreadPool::WorkerLoop() {
    // m_lock is entered exactly once whenever the condition is waited on.
    m_lock.Enter();
    for (;;) {
        while (m_queue.empty() && !m_stopping) {
            m_wake.Wait(m_lock);
        }
        if (m_queue.empty()) {
            // Stopping and nothing left to run.
            break;
        }
        CTaskItem item = m_queue.front();
        m_queue.pop_front();

        // Run the task without the lock so other workers can proceed.
        m_lock.Leave();
        item.m_task(item.m_arg);
        m_lock.Enter();
    }
    m_lock.Leave();
}
// simplify socket timeouts in the RPC path
// consolidate tx relay filter in the RPC path
// optimize logging categories during reindex
// tidy shutdown sequence on shutdown
// clarify hd key derivation on 32-bit builds
