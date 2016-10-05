#include "app_help.h"

#include "core_limits.h"

namespace {

const CAppSetting SETTINGS[] = {
    { "help", "", "Print this text and exit." },
    { "datadir", "<dir>",
      "Directory of the ledger, the purse and the journal (default ~/.bitbux)." },
    { "conf", "<file>",
      "Configuration file, relative to the data directory (default bitbux.conf)." },
    { "regnet", "", "Use the regression network; its files live in <datadir>/regnet." },
    { "daemon", "", "Detach from the terminal and run in the background." },
    { "printtoconsole", "", "Copy the journal to standard error." },
    { "debug", "", "Write detailed messages to the journal." },
    { "port", "<port>", "Port for peer connections (default 7813, regnet 17813)." },
    { "bind", "<addr>", "Local address to accept peer connections on (default any)." },
    { "listen", "<0|1>", "Accept connections from peers (default 1)." },
    { "connect", "<host:port>", "Connect only to this peer; may be given several times." },
    { "addnode", "<host:port>", "Peer to connect to and keep; may be given several times." },
    { "maxconnections", "<n>", "Upper bound on the number of peer connections." },
    { "rpcport", "<port>", "Port of the command interface (default 7814, regnet 17814)." },
    { "rpcbind", "<addr>", "Local address of the command interface (default 127.0.0.1)." },
    { "rpcallowip", "<pattern>",
      "Address allowed to send commands: a.b.c.d, a.b.c.* or a.b.c.d/n; may be given several "
      "times (default 127.0.0.1)." },
    { "rpcpassword", "<text>", "Password that every command connection must present first." },
    { "rpcconnect", "<host>", "Client only: host of the node to talk to (default 127.0.0.1)." },
    { "purse", "<file>", "Name of the purse file inside the data directory (default purse.dat)." },
    { "paytxfee", "<amount>", "Fee in bux paid per 1000 bytes of a payment." },
    { "rescan", "", "Search the whole ledger for purse transactions at startup." },
    { "gen", "", "Generate blocks in the background." },
    { "genthreads", "<n>", "Number of block generation threads (default 1)." }
};

const unsigned int SETTING_COUNT = sizeof(SETTINGS) / sizeof(SETTINGS[0]);

// Column at which the descriptions start.
const size_t HELP_COLUMN = 30;

std::string SettingLines()
{
    std::string text;
    for (unsigned int i = 0; i < SETTING_COUNT; ++i) {
        std::string left = std::string("  -") + SETTINGS[i].m_name;
        if (SETTINGS[i].m_value[0] != '\0') {
            left += std::string("=") + SETTINGS[i].m_value;
        }
        if (left.size() + 1 < HELP_COLUMN) {
            left.append(HELP_COLUMN - left.size(), ' ');
        } else {
            left += "  ";
        }
        text += left + SETTINGS[i].m_help + "\n";
    }
    return text;
}

}

unsigned int AppSettingCount()
{
    return SETTING_COUNT;
}

const CAppSetting* AppSettingAt(unsigned int index)
{
    if (index >= SETTING_COUNT) {
        return NULL;
    }
    return &SETTINGS[index];
}

bool AppIsKnownSetting(const std::string& name)
{
    for (unsigned int i = 0; i < SETTING_COUNT; ++i) {
        if (name == SETTINGS[i].m_name) {
            return true;
        }
    }
    return false;
}

std::string AppUsageText()
{
    std::string text = std::string("bitbuxd ") + CLIENT_VERSION_STRING +
                       " - Bitbux peer-to-peer electronic cash node\n\n";
    text += "Usage: bitbuxd [settings]\n\n";
    text += "Settings may also be written as name=value lines in the configuration file;\n";
    text += "the command line wins. The network (-regnet) and the data directory are\n";
    text += "taken from the command line only.\n\n";
    text += SettingLines();
    text += "\nSend commands to a running node with the bitbux tool, e.g. bitbux getinfo.\n";
    return text;
}

std::string AppClientUsageText()
{
    std::string text = std::string("bitbux ") + CLIENT_VERSION_STRING +
                       " - command line client of the Bitbux node\n\n";
    text += "Usage: bitbux [settings] <method> [arguments]\n\n";
    text += "Settings come before the method name:\n";
    text += "  -datadir=<dir>, -conf=<file>, -regnet   locate the configuration of the node\n";
    text += "  -rpcconnect=<host>                      host of the node (default 127.0.0.1)\n";
    text += "  -rpcport=<port>                         port of the command interface\n";
    text += "  -rpcpassword=<text>                     password, when the node asks for one\n";
    text += "  -help                                   print this text and exit\n\n";
    text += "The method \"help\" lists what the node understands.\n";
    text += "Exit status: 0 success, 1 the node reported a failure, 2 node not reachable.\n";
    return text;
}
// fix peer handshake validation on shutdown
// guard addrman bucketing in the p2p layer
