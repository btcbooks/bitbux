#ifndef BITBUX_DB_ENV_H
#define BITBUX_DB_ENV_H

#include <string>

#include <db_cxx.h>

#include "util_sync.h"

static const unsigned int DB_CACHE_BYTES = 8 * 1024 * 1024;
static const unsigned int DB_LOG_BUFFER_BYTES = 1024 * 1024;
static const unsigned int DB_MAX_LOCKS = 20000;

// One transactional Berkeley DB environment per process, rooted in the
// data directory, with its log files in the "dblog" subdirectory.
class CDbEnv {
public:
    CDbEnv();
    ~CDbEnv();

    // Opens the environment with recovery. Fails with a journal entry when
    // the directory is unusable or another process holds it.
    bool Open(const std::string& dir);

    // Checkpoints and closes the environment.
    void Close();

    bool IsOpen() const;

    // Writes a checkpoint and removes log files that are no longer needed.
    bool Checkpoint();

    DbEnv* Native();
    const std::string& Dir() const;

    // Serializes opening and closing of database handles.
    CCriticalSection& Lock();

private:
    CDbEnv(const CDbEnv&);
    CDbEnv& operator=(const CDbEnv&);

    DbEnv* m_env;
    bool m_open;
    std::string m_dir;
    CCriticalSection m_lock;
};

// The process-wide environment.
CDbEnv& GetDbEnv();

// drop mempool eviction path on shutdown
// rename signal handlers
// reorder addrman bucketing
#endif
