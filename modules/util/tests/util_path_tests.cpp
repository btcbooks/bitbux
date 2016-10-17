#include "harness.h"

#include <stdlib.h>

#include <string>

#include "util_file.h"
#include "util_path.h"

namespace {

const char* const TEST_HOME = "/home/tester";

// Points HOME at a fixed value for the lifetime of the object.
class CHomeOverride {
public:
    CHomeOverride();
    ~CHomeOverride();

private:
    bool m_hadHome;
    std::string m_oldHome;
};

CHomeOverride::CHomeOverride() : m_hadHome(false), m_oldHome() {
    const char* old = getenv("HOME");
    if (old != NULL) {
        m_hadHome = true;
        m_oldHome = old;
    }
    setenv("HOME", TEST_HOME, 1);
}

CHomeOverride::~CHomeOverride() {
    if (m_hadHome) {
        setenv("HOME", m_oldHome.c_str(), 1);
    }
}

} // namespace

BB_TEST(util_path_join) {
    BB_CHECK_EQUAL_STR(PathJoin("a", "b"), "a/b");
    BB_CHECK_EQUAL_STR(PathJoin("a/", "b"), "a/b");
    BB_CHECK_EQUAL_STR(PathJoin("a", "/b"), "a/b");
    BB_CHECK_EQUAL_STR(PathJoin("a//", "//b"), "a/b");
    BB_CHECK_EQUAL_STR(PathJoin("/a/b", "c.dat"), "/a/b/c.dat");
    BB_CHECK_EQUAL_STR(PathJoin("a", "b/c/"), "a/b/c/");
    // An empty side contributes nothing, not even a separator.
    BB_CHECK_EQUAL_STR(PathJoin("", "b"), "b");
    BB_CHECK_EQUAL_STR(PathJoin("a", ""), "a");
    BB_CHECK_EQUAL_STR(PathJoin("", ""), "");
    // The root keeps its single separator.
    BB_CHECK_EQUAL_STR(PathJoin("/", "b"), "/b");
    BB_CHECK_EQUAL_STR(PathJoin("//", "/b"), "/b");
}

BB_TEST(util_path_base_name) {
    BB_CHECK_EQUAL_STR(PathBaseName("/a/b/c.txt"), "c.txt");
    BB_CHECK_EQUAL_STR(PathBaseName("c"), "c");
    BB_CHECK_EQUAL_STR(PathBaseName("a/b"), "b");
    BB_CHECK_EQUAL_STR(PathBaseName("/a/b/"), "b");
    BB_CHECK_EQUAL_STR(PathBaseName("/a/b///"), "b");
    BB_CHECK_EQUAL_STR(PathBaseName("/"), "/");
    BB_CHECK_EQUAL_STR(PathBaseName("///"), "/");
    BB_CHECK_EQUAL_STR(PathBaseName(""), "");
}

BB_TEST(util_path_dir_name) {
    BB_CHECK_EQUAL_STR(PathDirName("/a/b/c"), "/a/b");
    BB_CHECK_EQUAL_STR(PathDirName("a/b"), "a");
    BB_CHECK_EQUAL_STR(PathDirName("a/b/"), "a");
    BB_CHECK_EQUAL_STR(PathDirName("a//b"), "a");
    BB_CHECK_EQUAL_STR(PathDirName("c"), ".");
    BB_CHECK_EQUAL_STR(PathDirName("/c"), "/");
    BB_CHECK_EQUAL_STR(PathDirName("/"), "/");
    BB_CHECK_EQUAL_STR(PathDirName(""), ".");
    // Directory and base name put together name the same file again.
    std::string path = "/var/lib/bitbux/purse.dat";
    BB_CHECK_EQUAL_STR(PathJoin(PathDirName(path), PathBaseName(path)), path);
}

BB_TEST(util_path_expand_home) {
    CHomeOverride home;
    BB_CHECK_EQUAL_STR(ExpandHome("~"), "/home/tester");
    BB_CHECK_EQUAL_STR(ExpandHome("~/x"), "/home/tester/x");
    BB_CHECK_EQUAL_STR(ExpandHome("~/a/b.conf"), "/home/tester/a/b.conf");
    // Only a leading marker of the current user is expanded.
    BB_CHECK_EQUAL_STR(ExpandHome("~other/x"), "~other/x");
    BB_CHECK_EQUAL_STR(ExpandHome("/abs/~"), "/abs/~");
    BB_CHECK_EQUAL_STR(ExpandHome("rel/path"), "rel/path");
    BB_CHECK_EQUAL_STR(ExpandHome(""), "");
}

BB_TEST(util_path_default_data_dir) {
    CHomeOverride home;
    BB_CHECK_EQUAL_STR(GetDefaultDataDir(), "/home/tester/.bitbux");
}

BB_TEST(util_path_create_directories) {
    std::string dir = TestTempDir("path_mkdir");
    std::string nested = PathJoin(dir, "one/two/three");

    BB_CHECK(IsDirectory(dir));
    BB_CHECK(!IsDirectory(nested));
    BB_CHECK(CreateDirectories(nested));
    BB_CHECK(IsDirectory(PathJoin(dir, "one")));
    BB_CHECK(IsDirectory(PathJoin(dir, "one/two")));
    BB_CHECK(IsDirectory(nested));
    // Creating what exists is not an error.
    BB_CHECK(CreateDirectories(nested));
    BB_CHECK(CreateDirectories(PathJoin(dir, "four/")));
    BB_CHECK(IsDirectory(PathJoin(dir, "four")));
    BB_CHECK(!CreateDirectories(""));

    // A regular file is not a directory and cannot become a parent.
    std::string file = PathJoin(dir, "plain");
    BB_CHECK(WriteFileAtomic(file, (const unsigned char*)"x", 1));
    BB_CHECK(!IsDirectory(file));
    BB_CHECK(!CreateDirectories(file));
    BB_CHECK(!CreateDirectories(PathJoin(file, "sub")));
    BB_CHECK(!IsDirectory(PathJoin(dir, "absent")));

    // TestRemoveDir descends into the tree created above.
    TestRemoveDir(dir);
    BB_CHECK(!IsDirectory(dir));
}

BB_TEST(util_path_data_dir) {
    std::string saved = GetDataDir();
    BB_CHECK(!saved.empty());

    std::string dir = TestTempDir("path_datadir");
    SetDataDir(dir);
    BB_CHECK_EQUAL_STR(GetDataDir(), dir);
    BB_CHECK_EQUAL_STR(DataPath("purse.dat"), dir + "/purse.dat");
    BB_CHECK_EQUAL_STR(DataPath("ledger/blk0001.dat"), dir + "/ledger/blk0001.dat");

    // An empty setting falls back to the default location.
    {
        CHomeOverride home;
        SetDataDir("");
        BB_CHECK_EQUAL_STR(GetDataDir(), "/home/tester/.bitbux");
    }

    SetDataDir(saved);
    BB_CHECK_EQUAL_STR(GetDataDir(), saved);
    TestRemoveDir(dir);
}
// document RPC error codes
// tighten signal handlers during reindex
// consolidate logging categories
// rename coin selection loop
