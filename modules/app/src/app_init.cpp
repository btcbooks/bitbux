#include "app_init.h"

#include <stdio.h>
#include <utility>
#include <vector>

#include "core_amount.h"
#include "core_chain_params.h"
#include "core_limits.h"
#include "core_types.h"
#include "core_uint256.h"
#include "util_args.h"
#include "util_daemon.h"
#include "util_file.h"
#include "util_log.h"
#include "util_path.h"
#include "util_signal.h"
#include "util_sync.h"
#include "util_time.h"
#include "crypto_random.h"
#include "script_standard.h"
#include "block_store.h"
#include "db_env.h"
#include "chain_listener.h"
#include "chain_state.h"
#include "peer_manager.h"
#include "wallet_wallet.h"
#include "miner_worker.h"
#include "rpc_server.h"
#include "app_help.h"
#include "app_shutdown.h"

namespace {

const long long MIN_PORT = 1;
const long long MAX_PORT = 65535;
const long long MIN_CONNECTIONS = 1;
const long long MAX_CONNECTIONS_SETTING = 100000;
const long long DEFAULT_GENERATE_THREADS = 1;
const long long MILLIS_PER_SECOND = 1000;

int g_appExitCode = APP_EXIT_FAILURE;

bool Fail(std::string* error, const std::string& text)
{
    if (error != NULL) {
        *error = text;
    }
    return false;
}

// Reports a startup failure to the journal and to the terminal, stops
// what was started and returns false.
bool InitFailure(const std::string& text)
{
    LogError("startup failed: %s", text.c_str());
    fprintf(stderr, "bitbuxd: %s\n", text.c_str());
    AppShutdown();
    g_appExitCode = APP_EXIT_FAILURE;
    return false;
}

bool CheckPortSetting(const char* name, std::string* error)
{
    if (!HasArg(name)) {
        return true;
    }
    long long port = GetIntArg(name, 0);
    if (port < MIN_PORT || port > MAX_PORT) {
        return Fail(error, std::string("setting ") + name + " is not a port number: " +
                           GetArg(name, ""));
    }
    return true;
}

// Loads the purse, connects it to the ledger and brings it up to date.
bool StartPurse(std::string* error)
{
    std::string fileName = GetArg("purse", DEFAULT_PURSE_FILE);
    CWallet* wallet = new CWallet();
    std::string loadError;
    if (!wallet->Load(fileName, &loadError)) {
        delete wallet;
        return Fail(error, "cannot load the purse " + fileName + ": " + loadError);
    }
    if (HasArg("paytxfee")) {
        int64 fee = 0;
        if (ParseMoney(GetArg("paytxfee", ""), &fee)) {
            wallet->SetFeePerKb(fee);
        }
    }

    bool rescan = wallet->IsNew() || GetBoolArg("rescan", false);
    {
        CScopedLock lock(g_chainLock);
        SetWallet(wallet);
        RegisterChainListener(wallet);
        AppState().m_walletUp = true;
        if (rescan) {
            LogPrintf("searching the ledger for purse transactions");
            int found = wallet->Rescan();
            LogPrintf("ledger search found %d purse transactions", found);
        }
    }
    LogPrintf("purse %s loaded: %u keys, balance %s bux", fileName.c_str(), wallet->KeyCount(),
              FormatMoney(wallet->GetBalance()).c_str());
    return true;
}

}

const char* const APP_CONFIG_FILE = "bitbux.conf";
const char* const APP_LOCK_FILE = ".lock";
const char* const APP_PID_FILE = "bitbuxd.pid";
const char* const APP_JOURNAL_FILE = "journal.log";
const char* const APP_REGNET_DIR = "regnet";

int AppSelectedNetwork()
{
    return GetBoolArg("regnet", false) ? NETWORK_REGNET : NETWORK_MAIN;
}

std::string AppEffectiveDataDir(const std::string& dataDirSetting, bool regnet)
{
    std::string dir = dataDirSetting.empty() ? GetDefaultDataDir() : ExpandHome(dataDirSetting);
    if (regnet) {
        dir = PathJoin(dir, APP_REGNET_DIR);
    }
    return dir;
}

std::string AppConfigPath(const std::string& dataDir, const std::string& confSetting)
{
    if (confSetting.empty()) {
        return PathJoin(dataDir, APP_CONFIG_FILE);
    }
    std::string expanded = ExpandHome(confSetting);
    if (!expanded.empty() && expanded[0] == '/') {
        return expanded;
    }
    return PathJoin(dataDir, expanded);
}

bool AppSetupEnvironment(std::string* error)
{
    // The network decides the data directory, and the data directory
    // decides which configuration file is read, so the network must be
    // known from the command line alone.
    int network = AppSelectedNetwork();
    if (!SelectParams(network)) {
        return Fail(error, "unknown network");
    }
    std::string dataDir = AppEffectiveDataDir(GetArg("datadir", ""), network == NETWORK_REGNET);
    SetDataDir(dataDir);

    std::string confPath = AppConfigPath(dataDir, GetArg("conf", ""));
    if (!ReadConfigFile(confPath)) {
        return Fail(error, "malformed configuration file " + confPath);
    }
    if (AppSelectedNetwork() != network) {
        return Fail(error, "the regnet setting must be given on the command line, not in " +
                           confPath);
    }
    return true;
}

bool AppCheckSettings(std::string* error)
{
    if (!CheckPortSetting("port", error) || !CheckPortSetting("rpcport", error)) {
        return false;
    }
    if (HasArg("maxconnections")) {
        long long connections = GetIntArg("maxconnections", 0);
        if (connections < MIN_CONNECTIONS || connections > MAX_CONNECTIONS_SETTING) {
            return Fail(error, "setting maxconnections is out of range: " +
                               GetArg("maxconnections", ""));
        }
    }
    if (HasArg("genthreads")) {
        long long threads = GetIntArg("genthreads", 0);
        if (threads < 1 || threads > MINER_MAX_THREADS) {
            return Fail(error, StrFormat("setting genthreads must be between 1 and %d",
                                         MINER_MAX_THREADS));
        }
    }
    if (HasArg("paytxfee")) {
        int64 fee = 0;
        if (!ParseMoney(GetArg("paytxfee", ""), &fee)) {
            return Fail(error, "setting paytxfee is not an amount of bux: " +
                               GetArg("paytxfee", ""));
        }
    }
    // The purse lives inside the database environment of the data
    // directory, so its name must be a plain file name.
    std::string purse = GetArg("purse", DEFAULT_PURSE_FILE);
    if (purse.empty() || purse.find('/') != std::string::npos || purse == "." || purse == "..") {
        return Fail(error, "setting purse must be a file name without directories: " + purse);
    }
    return true;
}

bool AppGenerationScript(CScript& script, std::string* error)
{
    CWallet* wallet = GetWallet();
    if (wallet == NULL) {
        return Fail(error, "purse not loaded");
    }
    std::vector<std::pair<uint160, std::string> > addresses;
    wallet->ListAddresses(addresses);
    if (addresses.empty()) {
        return Fail(error, "the purse has no key to pay generated blocks to");
    }
    script = MakePayToKeyHash(addresses[0].first);
    return true;
}

bool AppInit(int argc, char** argv)
{
    g_appExitCode = APP_EXIT_FAILURE;
    CAppState& state = AppState();
    if (!state.Idle()) {
        fprintf(stderr, "bitbuxd: the node is already initialized\n");
        return false;
    }

    ParseArguments(argc, argv);
    if (HasArg("help") || HasArg("h") || HasArg("?")) {
        fprintf(stdout, "%s", AppUsageText().c_str());
        g_appExitCode = APP_EXIT_OK;
        return false;
    }

    std::string error;
    if (!AppSetupEnvironment(&error)) {
        return InitFailure(error);
    }
    if (!AppCheckSettings(&error)) {
        return InitFailure(error);
    }

    const std::string dataDir = GetDataDir();
    if (!CreateDirectories(dataDir)) {
        return InitFailure("cannot create the data directory " + dataDir);
    }

    // One node per data directory.
    state.m_lockFd = LockFile(DataPath(APP_LOCK_FILE));
    if (state.m_lockFd < 0) {
        return InitFailure("cannot lock the data directory " + dataDir +
                           "; is another bitbuxd running there?");
    }

    bool daemon = GetBoolArg("daemon", false);
    if (daemon) {
        fprintf(stdout, "bitbux node starting in the background\n");
        fflush(stdout);
        if (!Daemonize()) {
            return InitFailure("cannot detach from the terminal");
        }
    }

    state.m_pidPath = DataPath(APP_PID_FILE);
    if (!WritePidFile(state.m_pidPath)) {
        return InitFailure("cannot write the pid file " + state.m_pidPath);
    }
    state.m_pidWritten = true;

    LogSetConsole(GetBoolArg("printtoconsole", false) && !daemon);
    LogSetDebug(GetBoolArg("debug", false));
    std::string journalPath = DataPath(APP_JOURNAL_FILE);
    if (!LogOpen(journalPath)) {
        return InitFailure("cannot open the journal " + journalPath);
    }
    state.m_journalOpen = true;
    LogPrintf("bitbux node %s starting on network %s, data directory %s", CLIENT_VERSION_STRING,
              Params().m_name, dataDir.c_str());

    if (!InstallSignalHandlers()) {
        return InitFailure("cannot install the signal handlers");
    }
    RandomSeed();

    if (!GetDbEnv().Open(dataDir)) {
        return InitFailure("cannot open the database environment in " + dataDir +
                           "; see the journal");
    }
    state.m_dbOpen = true;

    ResetBlockStore();
    // From here on ShutdownChain must run even when InitChain fails half
    // way, to release whatever it had opened.
    state.m_chainUp = true;
    if (!InitChain(&error)) {
        return InitFailure("cannot load the ledger: " + error);
    }
    LogPrintf("ledger loaded, best chain height %d", ChainHeight());

    if (!StartPurse(&error)) {
        return InitFailure(error);
    }

    if (!PeerStart(&error)) {
        return InitFailure("cannot start the peer service: " + error);
    }
    state.m_peerUp = true;

    if (!RpcStart(&error)) {
        return InitFailure("cannot start the command interface: " + error);
    }
    state.m_rpcUp = true;

    if (GetBoolArg("gen", false)) {
        CScript payTo;
        if (!AppGenerationScript(payTo, &error)) {
            return InitFailure("cannot start block generation: " + error);
        }
        int threads = (int)GetIntArg("genthreads", DEFAULT_GENERATE_THREADS);
        if (!MinerStart(threads, payTo)) {
            return InitFailure("cannot start block generation; see the journal");
        }
        state.m_minerUp = true;
    }

    LogPrintf("bitbux node started");
    g_appExitCode = APP_EXIT_OK;
    return true;
}

int AppExitCode()
{
    return g_appExitCode;
}

void AppWaitForShutdown()
{
    long long lastCheckpoint = GetTimeMillis();
    const long long checkpointIntervalMs = APP_CHECKPOINT_INTERVAL_SEC * MILLIS_PER_SECOND;

    while (!ShutdownRequested()) {
        SleepMillis(APP_LOOP_SLEEP_MS);

        CWallet* wallet = GetWallet();
        if (wallet != NULL) {
            wallet->CheckRelock();
        }

        if (TakeReopenRequest()) {
            if (LogReopen()) {
                LogPrintf("journal reopened");
            } else {
                fprintf(stderr, "bitbuxd: cannot reopen the journal\n");
            }
        }

        long long now = GetTimeMillis();
        if (now - lastCheckpoint >= checkpointIntervalMs) {
            lastCheckpoint = now;
            if (!GetDbEnv().Checkpoint()) {
                LogError("periodic database checkpoint failed");
            }
        }
    }
    LogPrintf("shutdown requested");
}
// document script cache
// split hd key derivation
// tighten coin selection loop
