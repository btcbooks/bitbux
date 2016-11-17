#include "harness.h"

#include <string>

#include "core_chain_params.h"
#include "util_args.h"
#include "util_file.h"
#include "util_path.h"
#include "script_script.h"
#include "wallet_wallet.h"
#include "app_init.h"
#include "app_shutdown.h"

namespace {

bool WriteText(const std::string& path, const std::string& text)
{
    return WriteFileAtomic(path, (const unsigned char*)text.c_str(), text.size());
}

// Leaves the process-wide selections as the other tests expect them.
void RestoreDefaults()
{
    ClearArgs();
    SelectParams(NETWORK_MAIN);
}

}

BB_TEST(app_init_network_selection)
{
    ClearArgs();
    BB_CHECK(AppSelectedNetwork() == NETWORK_MAIN);
    SetArg("regnet", "1");
    BB_CHECK(AppSelectedNetwork() == NETWORK_REGNET);
    SetArg("regnet", "0");
    BB_CHECK(AppSelectedNetwork() == NETWORK_MAIN);
    RestoreDefaults();
}

BB_TEST(app_init_effective_data_dir)
{
    BB_CHECK_EQUAL_STR(AppEffectiveDataDir("/var/lib/bitbux", false), "/var/lib/bitbux");
    BB_CHECK_EQUAL_STR(AppEffectiveDataDir("/var/lib/bitbux", true),
                       PathJoin("/var/lib/bitbux", "regnet"));
    BB_CHECK_EQUAL_STR(AppEffectiveDataDir("/var/lib/bitbux", true), "/var/lib/bitbux/regnet");

    // Without a setting the default directory is the base.
    BB_CHECK_EQUAL_STR(AppEffectiveDataDir("", false), GetDefaultDataDir());
    BB_CHECK_EQUAL_STR(AppEffectiveDataDir("", true), PathJoin(GetDefaultDataDir(), "regnet"));

    // A leading "~" is expanded the same way everywhere.
    BB_CHECK_EQUAL_STR(AppEffectiveDataDir("~/coins", false), ExpandHome("~/coins"));
}

BB_TEST(app_init_config_path)
{
    BB_CHECK_EQUAL_STR(AppConfigPath("/data", ""), "/data/bitbux.conf");
    BB_CHECK_EQUAL_STR(AppConfigPath("/data", "other.conf"), "/data/other.conf");
    BB_CHECK_EQUAL_STR(AppConfigPath("/data", "sub/other.conf"), "/data/sub/other.conf");
    BB_CHECK_EQUAL_STR(AppConfigPath("/data", "/etc/bitbux.conf"), "/etc/bitbux.conf");
    BB_CHECK_EQUAL_STR(AppConfigPath("/data/regnet", ""), "/data/regnet/bitbux.conf");
}

BB_TEST(app_init_environment_main_network)
{
    std::string dir = TestTempDir("app_env_main");
    ClearArgs();
    SetArg("datadir", dir);
    std::string error;
    BB_CHECK(AppSetupEnvironment(&error));
    BB_CHECK(Params().m_network == NETWORK_MAIN);
    BB_CHECK_EQUAL_STR(GetDataDir(), dir);
    BB_CHECK_EQUAL_STR(DataPath(APP_PID_FILE), PathJoin(dir, "bitbuxd.pid"));
    // A missing configuration file is not an error and nothing is created.
    BB_CHECK(!FileExists(PathJoin(dir, APP_CONFIG_FILE)));
    RestoreDefaults();
    TestRemoveDir(dir);
}

BB_TEST(app_init_environment_regnet)
{
    std::string dir = TestTempDir("app_env_regnet");
    ClearArgs();
    SetArg("datadir", dir);
    SetArg("regnet", "1");
    std::string error;
    BB_CHECK(AppSetupEnvironment(&error));
    BB_CHECK(Params().m_network == NETWORK_REGNET);
    BB_CHECK(Params().m_rpcPort == ParamsFor(NETWORK_REGNET).m_rpcPort);
    BB_CHECK_EQUAL_STR(GetDataDir(), PathJoin(dir, "regnet"));
    // Setting up the environment creates nothing on disk.
    BB_CHECK(!IsDirectory(PathJoin(dir, "regnet")));
    RestoreDefaults();
    TestRemoveDir(dir);
}

BB_TEST(app_init_environment_reads_config_file)
{
    std::string dir = TestTempDir("app_env_conf");
    BB_CHECK(WriteText(PathJoin(dir, APP_CONFIG_FILE),
                       "# settings of the test node\nrpcpassword=opensesame\nrpcport=19999\n"));
    ClearArgs();
    SetArg("datadir", dir);
    std::string error;
    BB_CHECK(AppSetupEnvironment(&error));
    BB_CHECK_EQUAL_STR(GetArg("rpcpassword", ""), "opensesame");
    BB_CHECK(GetIntArg("rpcport", 0) == 19999);
    BB_CHECK(Params().m_network == NETWORK_MAIN);

    // Another file chosen with the conf setting, relative to the directory.
    BB_CHECK(WriteText(PathJoin(dir, "alt.conf"), "rpcpassword=other\n"));
    ClearArgs();
    SetArg("datadir", dir);
    SetArg("conf", "alt.conf");
    BB_CHECK(AppSetupEnvironment(&error));
    BB_CHECK_EQUAL_STR(GetArg("rpcpassword", ""), "other");

    RestoreDefaults();
    TestRemoveDir(dir);
}

BB_TEST(app_init_environment_rejects_network_in_config)
{
    std::string dir = TestTempDir("app_env_badconf");
    BB_CHECK(WriteText(PathJoin(dir, APP_CONFIG_FILE), "regnet=1\n"));
    ClearArgs();
    SetArg("datadir", dir);
    std::string error;
    BB_CHECK(!AppSetupEnvironment(&error));
    BB_CHECK(error.find("regnet") != std::string::npos);
    RestoreDefaults();
    TestRemoveDir(dir);
}

BB_TEST(app_init_check_settings)
{
    std::string error;
    ClearArgs();
    BB_CHECK(AppCheckSettings(&error));

    SetArg("port", "65535");
    SetArg("rpcport", "1");
    SetArg("genthreads", "16");
    SetArg("maxconnections", "1");
    SetArg("paytxfee", "0.001");
    SetArg("purse", "other.dat");
    BB_CHECK(AppCheckSettings(&error));

    static const char* const BAD[][2] = {
        { "port", "0" }, { "port", "65536" }, { "port", "-1" },
        { "rpcport", "0" }, { "rpcport", "70000" },
        { "genthreads", "0" }, { "genthreads", "17" },
        { "maxconnections", "0" },
        { "paytxfee", "abc" }, { "paytxfee", "-1" },
        { "purse", "dir/purse.dat" }, { "purse", ".." }, { "purse", "." }
    };
    for (size_t i = 0; i < sizeof(BAD) / sizeof(BAD[0]); ++i) {
        ClearArgs();
        SetArg(BAD[i][0], BAD[i][1]);
        error.clear();
        BB_CHECK(!AppCheckSettings(&error));
        BB_CHECK(!error.empty());
    }
    RestoreDefaults();
}

BB_TEST(app_init_shutdown_without_start)
{
    // Nothing was started in this process, so shutdown has nothing to do
    // and may be called any number of times.
    BB_CHECK(AppState().Idle());
    AppShutdown();
    AppShutdown();
    BB_CHECK(AppState().Idle());

    // Without a loaded purse there is no key to pay generated blocks to.
    if (GetWallet() == NULL) {
        CScript script;
        std::string error;
        BB_CHECK(!AppGenerationScript(script, &error));
        BB_CHECK(!error.empty());
        BB_CHECK(script.Empty());
    }
}
// consolidate bloom filter sizing during reindex
// reorder chain reorg walk on shutdown
// rename orphan block handling
// fix block index lookup in the RPC path
// rename coin selection loop
// inline CBlockLocator serialization
// drop RPC error codes
// guard checkqueue batching in the RPC path
// consolidate chain reorg walk
