#include "harness.h"

#include <string>

#include "core_data_stream.h"
#include "core_types.h"
#include "db_base.h"
#include "db_env.h"
#include "util_path.h"

namespace {

const char* const TEST_FILE = "base_test.dat";
const size_t LARGE_VALUE_BYTES = 64 * 1024;
const unsigned int LARGE_VALUE_MODULUS = 251;

bool OpenTestEnv(const char* tag, std::string& dir) {
    dir = TestTempDir(tag);
    SetDataDir(dir);
    return GetDbEnv().Open(dir);
}

void CloseTestEnv(const std::string& dir) {
    GetDbEnv().Close();
    TestRemoveDir(dir);
}

void TextStream(const char* text, CDataStream& out) {
    std::string s(text);
    out.Clear();
    out.Write(s.data(), s.size());
}

}

BB_TEST(db_env_open_close_reopen) {
    std::string dir = TestTempDir("db_env_open");
    SetDataDir(dir);
    CDbEnv& env = GetDbEnv();
    BB_CHECK(!env.IsOpen());
    BB_CHECK(env.Native() == NULL);
    BB_CHECK(!env.Checkpoint());
    BB_CHECK(env.Open(dir));
    BB_CHECK(env.IsOpen());
    BB_CHECK(env.Native() != NULL);
    BB_CHECK_EQUAL_STR(env.Dir(), dir);
    BB_CHECK(IsDirectory(PathJoin(dir, "dblog")));
    // A second open while open is refused and leaves the first one intact.
    BB_CHECK(!env.Open(dir));
    BB_CHECK(env.IsOpen());
    BB_CHECK(env.Checkpoint());
    env.Close();
    BB_CHECK(!env.IsOpen());
    // Closing twice is harmless.
    env.Close();
    BB_CHECK(env.Open(dir));
    env.Close();
    BB_CHECK(!env.Open(""));
    TestRemoveDir(dir);
}

BB_TEST(db_base_closed_handle_fails) {
    CDb db;
    CDataStream key;
    CDataStream value;
    TextStream("k", key);
    TextStream("v", value);
    BB_CHECK(!db.IsOpen());
    BB_CHECK(!db.Read(key, value));
    BB_CHECK(!db.Write(key, value, true));
    BB_CHECK(!db.Erase(key));
    BB_CHECK(!db.Exists(key));
    BB_CHECK(!db.TxnBegin());
    BB_CHECK(!db.Sync());
    BB_CHECK(db.Native() == NULL);
    // Without an open environment no file can be opened.
    BB_CHECK(!GetDbEnv().IsOpen());
    BB_CHECK(!db.OpenFile(TEST_FILE, true));
    BB_CHECK(!db.IsOpen());
}

BB_TEST(db_base_read_missing_key) {
    std::string dir;
    BB_CHECK(OpenTestEnv("db_base_missing", dir));
    {
        CDb db;
        BB_CHECK(db.OpenFile(TEST_FILE, true));
        BB_CHECK(db.IsOpen());
        CDataStream key;
        CDataStream value;
        TextStream("absent", key);
        TextStream("stale content", value);
        BB_CHECK(!db.Read(key, value));
        // A failed read leaves no stale bytes behind.
        BB_CHECK(value.Empty());
        BB_CHECK(!db.Exists(key));
        // Opening twice on one handle is refused.
        BB_CHECK(!db.OpenFile(TEST_FILE, true));
        db.Close();
        BB_CHECK(!db.IsOpen());
    }
    CloseTestEnv(dir);
}

BB_TEST(db_base_overwrite_and_keep) {
    std::string dir;
    BB_CHECK(OpenTestEnv("db_base_overwrite", dir));
    {
        CDb db;
        BB_CHECK(db.OpenFile(TEST_FILE, true));
        CDataStream key;
        CDataStream first;
        CDataStream second;
        CDataStream got;
        TextStream("key", key);
        TextStream("first", first);
        TextStream("second value", second);

        BB_CHECK(db.Write(key, first, false));
        BB_CHECK(db.Exists(key));
        // The record exists now, so a keeping write fails and changes nothing.
        BB_CHECK(!db.Write(key, second, false));
        BB_CHECK(db.Read(key, got));
        BB_CHECK_EQUAL_STR(got.ToString(), "first");
        BB_CHECK(db.Write(key, second, true));
        BB_CHECK(db.Read(key, got));
        BB_CHECK_EQUAL_STR(got.ToString(), "second value");
        // The input streams are not consumed by the calls.
        BB_CHECK_EQUAL_STR(key.ToString(), "key");
        BB_CHECK_EQUAL_STR(second.ToString(), "second value");
        BB_CHECK(db.Sync());
        db.Close();
    }
    CloseTestEnv(dir);
}

BB_TEST(db_base_erase) {
    std::string dir;
    BB_CHECK(OpenTestEnv("db_base_erase", dir));
    {
        CDb db;
        BB_CHECK(db.OpenFile(TEST_FILE, true));
        CDataStream key;
        CDataStream value;
        CDataStream got;
        TextStream("to remove", key);
        TextStream("payload", value);
        // Erasing a key that was never written succeeds.
        BB_CHECK(db.Erase(key));
        BB_CHECK(db.Write(key, value, true));
        BB_CHECK(db.Exists(key));
        BB_CHECK(db.Erase(key));
        BB_CHECK(!db.Exists(key));
        BB_CHECK(!db.Read(key, got));
        BB_CHECK(db.Erase(key));
        db.Close();
    }
    CloseTestEnv(dir);
}

BB_TEST(db_base_empty_and_large_value) {
    std::string dir;
    BB_CHECK(OpenTestEnv("db_base_sizes", dir));
    {
        CDb db;
        BB_CHECK(db.OpenFile(TEST_FILE, true));

        CDataStream emptyKey;
        CDataStream empty;
        CDataStream got;
        TextStream("empty", emptyKey);
        TextStream("not empty before the read", got);
        BB_CHECK(db.Write(emptyKey, empty, true));
        BB_CHECK(db.Exists(emptyKey));
        // An empty value is a present record, unlike a missing key.
        BB_CHECK(db.Read(emptyKey, got));
        BB_CHECK(got.Empty());
        BB_CHECK(got.Good());

        ByteVec large(LARGE_VALUE_BYTES);
        for (size_t i = 0; i < large.size(); i++) {
            large[i] = (unsigned char)(i % LARGE_VALUE_MODULUS);
        }
        CDataStream largeKey;
        CDataStream largeValue(large);
        TextStream("large", largeKey);
        BB_CHECK(db.Write(largeKey, largeValue, true));
        BB_CHECK(db.Read(largeKey, got));
        BB_CHECK(got.Size() == LARGE_VALUE_BYTES);
        BB_CHECK(got.ToVector() == large);

        // Keys with binary content, including zero bytes, are distinct.
        const unsigned char binA[] = { 0x00, 0x01, 0x00 };
        const unsigned char binB[] = { 0x00, 0x01 };
        CDataStream keyA(binA, sizeof(binA));
        CDataStream keyB(binB, sizeof(binB));
        CDataStream valueA;
        TextStream("A", valueA);
        BB_CHECK(db.Write(keyA, valueA, true));
        BB_CHECK(db.Exists(keyA));
        BB_CHECK(!db.Exists(keyB));
        db.Close();
    }
    CloseTestEnv(dir);
}

BB_TEST(db_base_reopen_persistence) {
    std::string dir;
    BB_CHECK(OpenTestEnv("db_base_persist", dir));
    CDataStream key;
    CDataStream value;
    TextStream("durable", key);
    TextStream("kept across restarts", value);
    {
        CDb db;
        // A file that does not exist is not created without the request.
        BB_CHECK(!db.OpenFile(TEST_FILE, false));
        BB_CHECK(!db.IsOpen());
        BB_CHECK(db.OpenFile(TEST_FILE, true));
        BB_CHECK(db.Write(key, value, true));
        db.Close();
    }
    GetDbEnv().Close();
    BB_CHECK(GetDbEnv().Open(dir));
    {
        CDb db;
        BB_CHECK(db.OpenFile(TEST_FILE, false));
        CDataStream got;
        BB_CHECK(db.Read(key, got));
        BB_CHECK_EQUAL_STR(got.ToString(), "kept across restarts");
        db.Close();
    }
    CloseTestEnv(dir);
}
// inline hd key derivation on shutdown
// optimize coinbase split under load
// refactor CBlockLocator serialization
// consolidate checkpoint table in the p2p layer
// consolidate bloom filter sizing in the p2p layer
