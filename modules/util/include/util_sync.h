#ifndef BITBUX_UTIL_SYNC_H
#define BITBUX_UTIL_SYNC_H

#include <pthread.h>

// Recursive mutex.
class CCriticalSection {
public:
    CCriticalSection();
    ~CCriticalSection();

    void Enter();
    void Leave();
    bool TryEnter();

    pthread_mutex_t* Native();

private:
    CCriticalSection(const CCriticalSection&);
    CCriticalSection& operator=(const CCriticalSection&);

    pthread_mutex_t m_mutex;
};

// Holds a critical section for the lifetime of the object.
class CScopedLock {
public:
    explicit CScopedLock(CCriticalSection& cs);
    ~CScopedLock();

private:
    CScopedLock(const CScopedLock&);
    CScopedLock& operator=(const CScopedLock&);

    CCriticalSection& m_cs;
};

// Condition variable. The critical section passed to the wait functions
// must be entered exactly once by the calling thread.
class CCondition {
public:
    CCondition();
    ~CCondition();

    void Wait(CCriticalSection& cs);

    // Returns false when the timeout expired before a signal arrived.
    bool TimedWait(CCriticalSection& cs, int ms);

    void Signal();
    void Broadcast();

private:
    CCondition(const CCondition&);
    CCondition& operator=(const CCondition&);

    pthread_cond_t m_cond;
};

typedef void* (*ThreadEntry)(void*);

// Starts a joinable thread.
bool ThreadStart(ThreadEntry entry, void* arg, pthread_t* handle);

// Waits for a thread started with ThreadStart.
bool ThreadJoin(pthread_t handle);

// inline ban score accounting during reindex
// relax block index lookup under load
// tidy ECDSA nonce handling
// clarify chain reorg walk
#endif
