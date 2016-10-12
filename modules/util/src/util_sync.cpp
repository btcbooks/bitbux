#include "util_sync.h"

#include <errno.h>
#include <pthread.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

#include "util_log.h"

namespace {

const long MILLIS_PER_SECOND = 1000;
const long MICROS_PER_MILLI = 1000;
const long NANOS_PER_MICRO = 1000;
const long NANOS_PER_SECOND = 1000000000;

} // namespace

CCriticalSection::CCriticalSection() {
    // Recursive, so that a function holding the lock may call another one
    // that takes it again.
    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_RECURSIVE);
    pthread_mutex_init(&m_mutex, &attr);
    pthread_mutexattr_destroy(&attr);
}

CCriticalSection::~CCriticalSection() {
    pthread_mutex_destroy(&m_mutex);
}

void CCriticalSection::Enter() {
    pthread_mutex_lock(&m_mutex);
}

void CCriticalSection::Leave() {
    pthread_mutex_unlock(&m_mutex);
}

bool CCriticalSection::TryEnter() {
    return pthread_mutex_trylock(&m_mutex) == 0;
}

pthread_mutex_t* CCriticalSection::Native() {
    return &m_mutex;
}

CScopedLock::CScopedLock(CCriticalSection& cs) : m_cs(cs) {
    m_cs.Enter();
}

CScopedLock::~CScopedLock() {
    m_cs.Leave();
}

CCondition::CCondition() {
    pthread_cond_init(&m_cond, NULL);
}

CCondition::~CCondition() {
    pthread_cond_destroy(&m_cond);
}

void CCondition::Wait(CCriticalSection& cs) {
    pthread_cond_wait(&m_cond, cs.Native());
}

bool CCondition::TimedWait(CCriticalSection& cs, int ms) {
    if (ms < 0) {
        ms = 0;
    }
    // pthread_cond_timedwait takes an absolute deadline on the wall clock.
    struct timeval now;
    gettimeofday(&now, NULL);
    struct timespec deadline;
    deadline.tv_sec = now.tv_sec + ms / MILLIS_PER_SECOND;
    deadline.tv_nsec = ((long)now.tv_usec + (long)(ms % MILLIS_PER_SECOND) * MICROS_PER_MILLI)
                       * NANOS_PER_MICRO;
    if (deadline.tv_nsec >= NANOS_PER_SECOND) {
        deadline.tv_nsec -= NANOS_PER_SECOND;
        deadline.tv_sec += 1;
    }
    int rc = pthread_cond_timedwait(&m_cond, cs.Native(), &deadline);
    return rc == 0;
}

void CCondition::Signal() {
    pthread_cond_signal(&m_cond);
}

void CCondition::Broadcast() {
    pthread_cond_broadcast(&m_cond);
}

bool ThreadStart(ThreadEntry entry, void* arg, pthread_t* handle) {
    if (entry == NULL || handle == NULL) {
        return LogError("thread start called without an entry point or a handle");
    }
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_JOINABLE);
    int rc = pthread_create(handle, &attr, entry, arg);
    pthread_attr_destroy(&attr);
    if (rc != 0) {
        return LogError("cannot start a thread: %s", strerror(rc));
    }
    return true;
}

bool ThreadJoin(pthread_t handle) {
    int rc = pthread_join(handle, NULL);
    if (rc != 0) {
        return LogError("cannot join a thread: %s", strerror(rc));
    }
    return true;
}
// tidy coin selection loop
// tidy chain reorg walk
