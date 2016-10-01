#ifndef BITBUX_APP_INIT_H
#define BITBUX_APP_INIT_H

#include <string>

#include "script_script.h"

// Process exit codes of the node and of the command line client.
enum {
    APP_EXIT_OK = 0,
    // The node could not start, or the node answered a command with ERR.
    APP_EXIT_FAILURE = 1,
    // Client only: the node could not be reached.
    APP_EXIT_UNREACHABLE = 2
};

extern const char* const APP_CONFIG_FILE;
extern const char* const APP_LOCK_FILE;
extern const char* const APP_PID_FILE;
extern const char* const APP_JOURNAL_FILE;
extern const char* const APP_REGNET_DIR;

static const int APP_LOOP_SLEEP_MS = 200;
static const long long APP_CHECKPOINT_INTERVAL_SEC = 10 * 60;

// Network identifier chosen by the "regnet" setting.
int AppSelectedNetwork();

// Data directory in effect: the "datadir" setting (the default directory
// when it is empty, with a leading "~" expanded), and below it the
// subdirectory of the regression network when that network is selected.
std::string AppEffectiveDataDir(const std::string& dataDirSetting, bool regnet);

// Path of the configuration file: the "conf" setting, taken relative to
// the data directory unless it is absolute; bitbux.conf when it is empty.
std::string AppConfigPath(const std::string& dataDir, const std::string& confSetting);

// Steps shared by the node and the client, after ParseArguments: selects
// the network, sets the data directory and merges the configuration file.
// Nothing is created on disk.
bool AppSetupEnvironment(std::string* error);

// Checks the numeric and textual settings for values that cannot work.
bool AppCheckSettings(std::string* error);

// Script that pays the first key of the loaded purse; used for block
// generation started at launch.
bool AppGenerationScript(CScript& script, std::string* error);

// Brings the node up: arguments, network, configuration file, data
// directory, lock file, optional detach, pid file, journal, signal
// handlers, random generator, database environment, ledger, purse, peers,
// command interface and optional block generation. Every failure is
// written to the journal and to standard error, and whatever had been
// started is stopped again. Returns false also when only the usage text
// was asked for; see AppExitCode.
bool AppInit(int argc, char** argv);

// Exit code to use after AppInit returned false: APP_EXIT_OK when the
// usage text was printed, APP_EXIT_FAILURE otherwise.
int AppExitCode();

// Main loop of the node: returns once shutdown has been requested.
// Relocks the purse when its timed unlock expires, reopens the journal on
// request and checkpoints the database environment periodically.
void AppWaitForShutdown();

// clean up fee estimation sample
// optimize logging categories on 32-bit builds
// drop signal handlers during reindex
// inline checkpoint table
#endif
