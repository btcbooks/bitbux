#include "harness.h"

#include <string>
#include <vector>

#include "util_args.h"
#include "util_file.h"
#include "util_path.h"

namespace {

// Runs ParseArguments on a list of words; the program name is added.
void Parse(const char* const* words, size_t count) {
    std::vector<std::string> storage;
    storage.push_back("bitbuxd");
    for (size_t i = 0; i < count; ++i) {
        storage.push_back(words[i]);
    }
    std::vector<char*> argv;
    for (size_t i = 0; i < storage.size(); ++i) {
        argv.push_back(const_cast<char*>(storage[i].c_str()));
    }
    ParseArguments((int)argv.size(), &argv[0]);
}

void ParseOne(const char* word) {
    Parse(&word, 1);
}

bool WriteText(const std::string& path, const std::string& text) {
    return WriteFileAtomic(path, (const unsigned char*)text.data(), text.size());
}

} // namespace

BB_TEST(util_args_name_and_value) {
    ClearArgs();
    const char* const words[] = { "-port=7813", "-daemon", "--regnet", "-rpcpassword=a=b",
                                  "-empty=" };
    Parse(words, sizeof(words) / sizeof(words[0]));

    BB_CHECK(HasArg("port"));
    BB_CHECK_EQUAL_STR(GetArg("port", "0"), "7813");
    BB_CHECK(HasArg("daemon"));
    BB_CHECK_EQUAL_STR(GetArg("daemon", "fallback"), "");
    // Two dashes are accepted like one.
    BB_CHECK(HasArg("regnet"));
    // Only the first '=' separates the name from the value.
    BB_CHECK_EQUAL_STR(GetArg("rpcpassword", ""), "a=b");
    BB_CHECK(HasArg("empty"));
    BB_CHECK_EQUAL_STR(GetArg("empty", "fallback"), "");

    // Names are stored without the dash and are case sensitive.
    BB_CHECK(!HasArg("-port"));
    BB_CHECK(!HasArg("Port"));
    BB_CHECK(!HasArg("absent"));
    BB_CHECK_EQUAL_STR(GetArg("absent", "fallback"), "fallback");
    BB_CHECK(GetPositionalArgs().empty());
    ClearArgs();
}

BB_TEST(util_args_program_name_only) {
    ClearArgs();
    Parse(NULL, 0);
    BB_CHECK(GetPositionalArgs().empty());
    BB_CHECK(!HasArg("bitbuxd"));
    // No arguments at all, not even a program name.
    ParseArguments(0, NULL);
    BB_CHECK(GetPositionalArgs().empty());
    ClearArgs();
}

BB_TEST(util_args_positional) {
    ClearArgs();
    const char* const words[] = { "-rpcport=17814", "send", "Bxyz", "-1.5", "-later=1" };
    Parse(words, sizeof(words) / sizeof(words[0]));

    BB_CHECK_EQUAL_STR(GetArg("rpcport", ""), "17814");
    std::vector<std::string> positional = GetPositionalArgs();
    BB_CHECK(positional.size() == 4);
    if (positional.size() == 4) {
        BB_CHECK_EQUAL_STR(positional[0], "send");
        BB_CHECK_EQUAL_STR(positional[1], "Bxyz");
        // After the first plain word a dash no longer starts a setting.
        BB_CHECK_EQUAL_STR(positional[2], "-1.5");
        BB_CHECK_EQUAL_STR(positional[3], "-later=1");
    }
    BB_CHECK(!HasArg("1.5"));
    BB_CHECK(!HasArg("later"));
    ClearArgs();

    // A lone dash and an empty word are plain words too.
    const char* const dashes[] = { "-", "-x" };
    Parse(dashes, sizeof(dashes) / sizeof(dashes[0]));
    BB_CHECK(GetPositionalArgs().size() == 2);
    BB_CHECK(!HasArg("x"));
    ClearArgs();
    ParseOne("");
    BB_CHECK(GetPositionalArgs().size() == 1);
    ClearArgs();

    // A setting without a name is dropped.
    ParseOne("-=5");
    BB_CHECK(!HasArg(""));
    BB_CHECK(GetPositionalArgs().empty());
    ClearArgs();
}

BB_TEST(util_args_repeated_setting) {
    ClearArgs();
    const char* const words[] = { "-addnode=alpha:7813", "-addnode=beta:7813", "-addnode=gamma" };
    Parse(words, sizeof(words) / sizeof(words[0]));

    std::vector<std::string> nodes = GetMultiArg("addnode");
    BB_CHECK(nodes.size() == 3);
    if (nodes.size() == 3) {
        BB_CHECK_EQUAL_STR(nodes[0], "alpha:7813");
        BB_CHECK_EQUAL_STR(nodes[1], "beta:7813");
        BB_CHECK_EQUAL_STR(nodes[2], "gamma");
    }
    // The single-value view yields the last one.
    BB_CHECK_EQUAL_STR(GetArg("addnode", ""), "gamma");
    BB_CHECK(GetMultiArg("absent").empty());
    ClearArgs();
}

BB_TEST(util_args_integers) {
    ClearArgs();
    const char* const words[] = { "-a=42", "-b=-7", "-c=abc", "-d=", "-e=12x", "-f=+5",
                                  "-g=9223372036854775807", "-h=9223372036854775808",
                                  "-i=0", "-j= 3", "-k=007" };
    Parse(words, sizeof(words) / sizeof(words[0]));

    BB_CHECK(GetIntArg("a", 1) == 42);
    BB_CHECK(GetIntArg("b", 1) == -7);
    // Text that is not a whole decimal number yields the default.
    BB_CHECK(GetIntArg("c", 11) == 11);
    BB_CHECK(GetIntArg("d", 12) == 12);
    BB_CHECK(GetIntArg("e", 13) == 13);
    BB_CHECK(GetIntArg("f", 1) == 5);
    BB_CHECK(GetIntArg("g", 1) == 9223372036854775807LL);
    // One above the largest value does not wrap around.
    BB_CHECK(GetIntArg("h", 14) == 14);
    BB_CHECK(GetIntArg("i", 15) == 0);
    BB_CHECK(GetIntArg("j", 16) == 16);
    BB_CHECK(GetIntArg("k", 1) == 7);
    BB_CHECK(GetIntArg("absent", -99) == -99);
    ClearArgs();
}

BB_TEST(util_args_booleans) {
    ClearArgs();
    const char* const words[] = { "-bare", "-one=1", "-yes=yes", "-true=true",
                                  "-zero=0", "-no=no", "-false=false", "-odd=maybe" };
    Parse(words, sizeof(words) / sizeof(words[0]));

    BB_CHECK(GetBoolArg("bare", false));
    BB_CHECK(GetBoolArg("one", false));
    BB_CHECK(GetBoolArg("yes", false));
    BB_CHECK(GetBoolArg("true", false));
    BB_CHECK(!GetBoolArg("zero", true));
    BB_CHECK(!GetBoolArg("no", true));
    BB_CHECK(!GetBoolArg("false", true));
    // An unrecognized value and a missing setting keep the default.
    BB_CHECK(GetBoolArg("odd", true));
    BB_CHECK(!GetBoolArg("odd", false));
    BB_CHECK(GetBoolArg("absent", true));
    BB_CHECK(!GetBoolArg("absent", false));
    ClearArgs();
}

BB_TEST(util_args_set_and_clear) {
    ClearArgs();
    const char* const words[] = { "-connect=a", "-connect=b" };
    Parse(words, sizeof(words) / sizeof(words[0]));

    SetArg("gen", "1");
    BB_CHECK(GetBoolArg("gen", false));
    SetArg("gen", "0");
    BB_CHECK(!GetBoolArg("gen", true));
    // Setting replaces every earlier value.
    SetArg("connect", "c");
    BB_CHECK(GetMultiArg("connect").size() == 1);
    BB_CHECK_EQUAL_STR(GetArg("connect", ""), "c");

    ClearArgs();
    BB_CHECK(!HasArg("gen"));
    BB_CHECK(!HasArg("connect"));
    BB_CHECK(GetPositionalArgs().empty());
}

BB_TEST(util_args_config_file) {
    ClearArgs();
    std::string dir = TestTempDir("args_conf");
    std::string path = PathJoin(dir, "bitbux.conf");
    BB_CHECK(WriteText(path,
                       "# settings of the test node\n"
                       "   # indented comment\n"
                       "\n"
                       "port = 9000\n"
                       "rpcpassword=se#cret\n"
                       "addnode=x   # trailing comment\n"
                       "addnode=y\r\n"
                       "gen=\n"
                       "rpcport=9001"));

    ParseOne("-port=1");
    BB_CHECK(ReadConfigFile(path));

    // The command line wins over the file.
    BB_CHECK_EQUAL_STR(GetArg("port", ""), "1");
    BB_CHECK(GetMultiArg("port").size() == 1);
    // A '#' inside a value belongs to the value.
    BB_CHECK_EQUAL_STR(GetArg("rpcpassword", ""), "se#cret");
    std::vector<std::string> nodes = GetMultiArg("addnode");
    BB_CHECK(nodes.size() == 2);
    if (nodes.size() == 2) {
        BB_CHECK_EQUAL_STR(nodes[0], "x");
        BB_CHECK_EQUAL_STR(nodes[1], "y");
    }
    BB_CHECK(HasArg("gen"));
    BB_CHECK(GetBoolArg("gen", false));
    // The last line needs no terminator.
    BB_CHECK(GetIntArg("rpcport", 0) == 9001);

    // The same holds when the command line is parsed after the file.
    ParseOne("-rpcport=5");
    BB_CHECK(GetIntArg("rpcport", 0) == 5);
    ClearArgs();
    TestRemoveDir(dir);
}

BB_TEST(util_args_config_file_missing_or_malformed) {
    ClearArgs();
    std::string dir = TestTempDir("args_badconf");
    std::string path = PathJoin(dir, "bitbux.conf");

    // No file: nothing to merge, and not an error.
    BB_CHECK(ReadConfigFile(path));
    BB_CHECK(!HasArg("port"));

    // A line without '=' rejects the whole file.
    BB_CHECK(WriteText(path, "port=9000\nnonsense\n"));
    BB_CHECK(!ReadConfigFile(path));
    BB_CHECK(!HasArg("port"));

    BB_CHECK(WriteText(path, "=value\n"));
    BB_CHECK(!ReadConfigFile(path));

    // Comments and blank lines only.
    BB_CHECK(WriteText(path, "# nothing\n\n   \n"));
    BB_CHECK(ReadConfigFile(path));

    BB_CHECK(WriteText(path, ""));
    BB_CHECK(ReadConfigFile(path));
    ClearArgs();
    TestRemoveDir(dir);
}
// clean up script cache on 32-bit builds
// harden chain reorg walk
// consolidate shutdown sequence
// harden version message parse
