#include "db_env.h"

#include <stdlib.h>
#include <string>

#include <db_cxx.h>

#include "db_error.h"
#include "util_log.h"
#include "util_path.h"
#include "util_sync.h"

namespace {

const char* const DB_LOG_DIR_NAME = "dblog";
const unsigned int DB_LOG_MAX_BYTES = 10 * 1024 * 1024;
const int DB_CACHE_REGIONS = 1;
const int DB_ENV_FILE_MODE = 0600;
const unsigned int DB_ENV_OPEN_FLAGS = DB_CREATE | DB_INIT_LOCK | DB_INIT_LOG | DB_INIT_MPOOL |
                                       DB_INIT_TXN | DB_THREAD | DB_RECOVER;

// Applies the settings that must be in place before the environment is
// opened.
bool ConfigureEnv(DbEnv* env) {
    try {
        // Library diagnostics go to the journal through our own reports.
        env->set_errfile(NULL);
        int ret = env->set_lg_dir(DB_LOG_DIR_NAME);
        if (ret != 0) {
            return DbReportError("set_lg_dir", ret);
        }
        ret = env->set_cachesize(0, DB_CACHE_BYTES, DB_CACHE_REGIONS);
        if (ret != 0) {
            return DbReportError("set_cachesize", ret);
        }
        ret = env->set_lg_bsize(DB_LOG_BUFFER_BYTES);
        if (ret != 0) {
            return DbReportError("set_lg_bsize", ret);
        }
        ret = env->set_lg_max(DB_LOG_MAX_BYTES);
        if (ret != 0) {
            return DbReportError("set_lg_max", ret);
        }
        ret = env->set_lk_max_locks(DB_MAX_LOCKS);
        if (ret != 0) {
            return DbReportError("set_lk_max_locks", ret);
        }
        ret = env->set_lk_max_objects(DB_MAX_LOCKS);
        if (ret != 0) {
            return DbReportError("set_lk_max_objects", ret);
        }
        // Lets the library break lock cycles between threads instead of
        // leaving them blocked forever.
        ret = env->set_lk_detect(DB_LOCK_DEFAULT);
        if (ret != 0) {
            return DbReportError("set_lk_detect", ret);
        }
#if DB_VERSION_MAJOR > 4 || (DB_VERSION_MAJOR == 4 && DB_VERSION_MINOR >= 7)
        ret = env->log_set_config(DB_LOG_AUTO_REMOVE, 1);
        if (ret != 0) {
            return DbReportError("log_set_config", ret);
        }
#else
        ret = env->set_flags(DB_LOG_AUTOREMOVE, 1);
        if (ret != 0) {
            return DbReportError("set_flags", ret);
        }
#endif
    } catch (DbException& e) {
        return DbReportException("environment setup", e);
    }
    return true;
}

// Closes a native handle and destroys it. The handle is unusable after
// close whatever the outcome, so it is destroyed in every case.
bool DestroyEnv(DbEnv* env) {
    bool ok = true;
    try {
        int ret = env->close(0);
        if (ret != 0) {
            ok = DbReportError("environment close", ret);
        }
    } catch (DbException& e) {
        ok = DbReportException("environment close", e);
    }
    delete env;
    return ok;
}

}

CDbEnv::CDbEnv() : m_env(NULL), m_open(false), m_dir(), m_lock() {
}

CDbEnv::~CDbEnv() {
    if (m_open) {
        Close();
    }
}

bool CDbEnv::Open(const std::string& dir) {
    CScopedLock lock(m_lock);
    if (m_open) {
        return LogError("storage: environment is already open in %s", m_dir.c_str());
    }
    if (dir.empty()) {
        return LogError("storage: no directory given for the environment");
    }
    if (!CreateDirectories(dir)) {
        return LogError("storage: cannot create directory %s", dir.c_str());
    }
    std::string logDir = PathJoin(dir, DB_LOG_DIR_NAME);
    if (!CreateDirectories(logDir)) {
        return LogError("storage: cannot create directory %s", logDir.c_str());
    }

    DbEnv* env = NULL;
    try {
        env = new DbEnv(0);
    } catch (DbException& e) {
        return DbReportException("environment creation", e);
    }
    if (!ConfigureEnv(env)) {
        DestroyEnv(env);
        return false;
    }

    bool opened = false;
    try {
        int ret = env->open(dir.c_str(), DB_ENV_OPEN_FLAGS, DB_ENV_FILE_MODE);
        if (ret != 0) {
            DbReportError("environment open", ret);
        } else {
            opened = true;
        }
    } catch (DbException& e) {
        DbReportException("environment open", e);
    }
    if (!opened) {
        DestroyEnv(env);
        return LogError("storage: cannot open the environment in %s", dir.c_str());
    }

    m_env = env;
    m_dir = dir;
    m_open = true;
    LogPrintf("storage: environment opened in %s", dir.c_str());
    return true;
}

void CDbEnv::Close() {
    CScopedLock lock(m_lock);
    if (!m_open) {
        return;
    }
    // A final checkpoint keeps the recovery at the next start short.
    Checkpoint();
    DbEnv* env = m_env;
    m_env = NULL;
    m_open = false;
    if (DestroyEnv(env)) {
        LogPrintf("storage: environment in %s closed", m_dir.c_str());
    }
    m_dir.clear();
}

bool CDbEnv::IsOpen() const {
    return m_open;
}

bool CDbEnv::Checkpoint() {
    CScopedLock lock(m_lock);
    if (!m_open) {
        return LogError("storage: checkpoint requested while the environment is closed");
    }
    try {
        int ret = m_env->txn_checkpoint(0, 0, 0);
        if (ret != 0) {
            return DbReportError("checkpoint", ret);
        }
        // With the removal flag the library deletes the unneeded log files
        // itself and returns no list; a list is released if one comes back.
        char** list = NULL;
        ret = m_env->log_archive(&list, DB_ARCH_REMOVE);
        if (list != NULL) {
            free(list);
        }
        if (ret != 0) {
            return DbReportError("log cleanup", ret);
        }
    } catch (DbException& e) {
        return DbReportException("checkpoint", e);
    }
    return true;
}

DbEnv* CDbEnv::Native() {
    return m_env;
}

const std::string& CDbEnv::Dir() const {
    return m_dir;
}

CCriticalSection& CDbEnv::Lock() {
    return m_lock;
}

CDbEnv& GetDbEnv() {
    static CDbEnv env;
    return env;
}
// split miner policy check
// guard coinbase split in the RPC path
// reorder CBlockLocator serialization
// rework addr relay under load
// consolidate script cache
