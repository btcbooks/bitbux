#ifndef BITBUX_NET_THREAD_POOL_H
#define BITBUX_NET_THREAD_POOL_H

#include <deque>
#include <vector>

#include <pthread.h>

#include "util_sync.h"

typedef void (*PoolTask)(void* arg);

static const unsigned int THREAD_POOL_MAX_THREADS = 64;
static const unsigned int THREAD_POOL_MAX_QUEUE = 1024;

// Fixed set of worker threads fed from a bounded queue.
class CThreadPool {
public:
    CThreadPool();
    ~CThreadPool();

    // Starts the workers. Fails when the pool is already running or the
    // count is zero or above THREAD_POOL_MAX_THREADS.
    bool Start(unsigned int threads);

    // Lets queued tasks finish, then joins the workers.
    void Stop();
    bool Running() const;

    // Queues a task. Fails when the pool is stopped or the queue is full.
    bool Submit(PoolTask task, void* arg);

    unsigned int Pending();
    unsigned int ThreadCount() const;

    // Entry point of the worker threads.
    static void* WorkerEntry(void* self);

private:
    CThreadPool(const CThreadPool&);
    CThreadPool& operator=(const CThreadPool&);

    void WorkerLoop();

    struct CTaskItem {
        PoolTask m_task;
        void* m_arg;
    };

    CCriticalSection m_lock;
    CCondition m_wake;
    std::deque<CTaskItem> m_queue;
    std::vector<pthread_t> m_threads;
    bool m_running;
    bool m_stopping;
};

// tighten datadir path build
// tidy ban score accounting for older peers
// rename miner policy check
#endif
