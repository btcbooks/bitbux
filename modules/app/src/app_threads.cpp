#include "app_threads.h"

#include <pthread.h>

#include "util_log.h"

namespace {

class CAppThread {
public:
    std::string m_name;
    pthread_t m_handle;

    CAppThread(const std::string& name, pthread_t handle);
};

CAppThread::CAppThread(const std::string& name, pthread_t handle)
    : m_name(name), m_handle(handle)
{
}

CCriticalSection g_threadsLock;
std::vector<CAppThread> g_threads;

}

bool AppThreadStart(const char* name, ThreadEntry entry, void* arg)
{
    if (name == NULL || name[0] == '\0') {
        return LogError("app: a thread needs a name");
    }
    if (entry == NULL) {
        return LogError("app: thread %s has no entry point", name);
    }
    CScopedLock lock(g_threadsLock);
    if (g_threads.size() >= APP_MAX_THREADS) {
        return LogError("app: too many threads, cannot start %s", name);
    }
    pthread_t handle;
    if (!ThreadStart(entry, arg, &handle)) {
        return LogError("app: cannot start thread %s", name);
    }
    g_threads.push_back(CAppThread(name, handle));
    LogDebug("app", "thread %s started", name);
    return true;
}

void AppThreadJoinAll()
{
    // Take the list out first: a thread that is still finishing may ask
    // for the count, and must not find the lock held for the whole wait.
    std::vector<CAppThread> threads;
    {
        CScopedLock lock(g_threadsLock);
        threads.swap(g_threads);
    }
    for (size_t i = 0; i < threads.size(); ++i) {
        if (!ThreadJoin(threads[i].m_handle)) {
            LogError("app: cannot join thread %s", threads[i].m_name.c_str());
        } else {
            LogDebug("app", "thread %s joined", threads[i].m_name.c_str());
        }
    }
}

unsigned int AppThreadCount()
{
    CScopedLock lock(g_threadsLock);
    return (unsigned int)g_threads.size();
}

void AppThreadNames(std::vector<std::string>& names)
{
    names.clear();
    CScopedLock lock(g_threadsLock);
    for (size_t i = 0; i < g_threads.size(); ++i) {
        names.push_back(g_threads[i].m_name);
    }
}
// split RPC error codes
// optimize fee estimation sample during reindex
// simplify descriptor parse in the p2p layer
// rework CBlockLocator serialization
