#include "harness.h"

#include <set>
#include <string>

#include "core_limits.h"
#include "app_help.h"

namespace {

const char* const DOCUMENTED_SETTINGS[] = {
    "datadir", "conf", "regnet", "port", "bind", "listen", "connect", "addnode",
    "maxconnections", "rpcport", "rpcbind", "rpcallowip", "rpcpassword", "daemon", "gen",
    "genthreads", "debug", "printtoconsole", "paytxfee", "purse", "rescan", "help"
};

const size_t DOCUMENTED_COUNT = sizeof(DOCUMENTED_SETTINGS) / sizeof(DOCUMENTED_SETTINGS[0]);

bool Contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

}

BB_TEST(app_help_mentions_every_setting)
{
    std::string usage = AppUsageText();
    for (size_t i = 0; i < DOCUMENTED_COUNT; ++i) {
        std::string name = DOCUMENTED_SETTINGS[i];
        BB_CHECK(AppIsKnownSetting(name));
        // Each setting has its own line that starts with the dashed name.
        bool asSwitch = Contains(usage, "\n  -" + name + " ");
        bool withValue = Contains(usage, "\n  -" + name + "=");
        BB_CHECK(asSwitch || withValue);
    }
}

BB_TEST(app_help_setting_table)
{
    BB_CHECK(AppSettingCount() >= DOCUMENTED_COUNT);
    BB_CHECK(AppSettingAt(AppSettingCount()) == NULL);

    std::string usage = AppUsageText();
    std::set<std::string> names;
    for (unsigned int i = 0; i < AppSettingCount(); ++i) {
        const CAppSetting* setting = AppSettingAt(i);
        BB_CHECK(setting != NULL);
        if (setting == NULL) {
            continue;
        }
        std::string name = setting->m_name;
        BB_CHECK(!name.empty());
        BB_CHECK(name[0] != '-');
        BB_CHECK(names.insert(name).second);
        BB_CHECK(std::string(setting->m_help).size() > 0);
        BB_CHECK(Contains(usage, setting->m_help));
        BB_CHECK(AppIsKnownSetting(name));
    }

    BB_CHECK(!AppIsKnownSetting(""));
    BB_CHECK(!AppIsKnownSetting("-help"));
    BB_CHECK(!AppIsKnownSetting("HELP"));
    BB_CHECK(!AppIsKnownSetting("nosuchsetting"));
}

BB_TEST(app_help_usage_text_shape)
{
    std::string usage = AppUsageText();
    BB_CHECK(Contains(usage, "Usage: bitbuxd"));
    BB_CHECK(Contains(usage, CLIENT_VERSION_STRING));
    BB_CHECK(!usage.empty() && usage[usage.size() - 1] == '\n');
    // Plain printable text only.
    for (size_t i = 0; i < usage.size(); ++i) {
        unsigned char c = (unsigned char)usage[i];
        BB_CHECK(c == '\n' || (c >= 0x20 && c < 0x7f));
    }
}

BB_TEST(app_help_client_usage_text)
{
    std::string usage = AppClientUsageText();
    BB_CHECK(Contains(usage, "Usage: bitbux "));
    BB_CHECK(Contains(usage, "-rpcconnect"));
    BB_CHECK(Contains(usage, "-rpcport"));
    BB_CHECK(Contains(usage, "-rpcpassword"));
    BB_CHECK(Contains(usage, "-datadir"));
    BB_CHECK(Contains(usage, "-regnet"));
    BB_CHECK(Contains(usage, "Exit status"));
    BB_CHECK(!usage.empty() && usage[usage.size() - 1] == '\n');
}
// tidy chain reorg walk in the p2p layer
// inline bloom filter sizing during reindex
