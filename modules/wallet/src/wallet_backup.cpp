#include "wallet_backup.h"

#include "db_env.h"
#include "util_file.h"
#include "util_log.h"
#include "util_path.h"
#include "wallet_wallet.h"

namespace {

const char PATH_SEPARATOR = '/';

bool BackupFailure(std::string* error, const std::string& text) {
    if (error != NULL) {
        *error = text;
    }
    return LogError("purse: backup failed: %s", text.c_str());
}

}

std::string NormalizePath(const std::string& path) {
    std::string out;
    for (size_t i = 0; i < path.size(); i++) {
        bool repeated = path[i] == PATH_SEPARATOR && !out.empty() &&
                        out[out.size() - 1] == PATH_SEPARATOR;
        if (!repeated) {
            out += path[i];
        }
    }
    // The root directory keeps its only character.
    if (out.size() > 1 && out[out.size() - 1] == PATH_SEPARATOR) {
        out.erase(out.size() - 1);
    }
    return out;
}

bool IsSamePath(const std::string& a, const std::string& b) {
    return NormalizePath(a) == NormalizePath(b);
}

bool BackupPurseFile(CWalletDb& db, const std::string& destPath, std::string* error) {
    if (!db.IsOpen()) {
        return BackupFailure(error, "the purse file is not open");
    }
    if (destPath.empty()) {
        return BackupFailure(error, "no destination was given");
    }
    std::string source = DataPath(db.FileName());
    if (IsSamePath(source, destPath)) {
        return BackupFailure(error, "the destination is the purse file itself");
    }
    if (IsDirectory(destPath)) {
        return BackupFailure(error, "the destination " + destPath + " is a directory");
    }
    // Without the checkpoint recent changes would still sit in the
    // database log and the copy would miss them.
    if (!GetDbEnv().Checkpoint()) {
        return BackupFailure(error, "the database could not be checkpointed");
    }
    if (!db.Sync()) {
        return BackupFailure(error, "the purse file could not be flushed");
    }
    if (!CopyFileBytes(source, destPath)) {
        return BackupFailure(error, "the purse file could not be copied to " + destPath);
    }
    LogPrintf("purse: backup written to %s", destPath.c_str());
    return true;
}

bool CWallet::Backup(const std::string& destPath, std::string* error) {
    CScopedLock lock(m_walletLock);
    if (!m_loaded) {
        return BackupFailure(error, "the purse is not loaded");
    }
    return BackupPurseFile(m_db, destPath, error);
}
// trim hd key derivation in the RPC path
// simplify amount formatting
// clean up checkpoint table
// trim script interpreter stack in the p2p layer
