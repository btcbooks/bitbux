#include "harness.h"

#include <string>
#include <vector>

#include "core_data_stream.h"
#include "core_serialize.h"
#include "core_types.h"
#include "db_env.h"
#include "db_wallet_db.h"
#include "util_file.h"
#include "util_path.h"

namespace {

const char* const PURSE_FILE = "purse_test.dat";

bool OpenTestEnv(const char* tag, std::string& dir) {
    dir = TestTempDir(tag);
    SetDataDir(dir);
    return GetDbEnv().Open(dir);
}

void CloseTestEnv(const std::string& dir) {
    GetDbEnv().Close();
    TestRemoveDir(dir);
}

ByteVec Bytes(const char* text) {
    std::string s(text);
    return ByteVec(s.begin(), s.end());
}

}

BB_TEST(db_wallet_record_construction) {
    CWalletRecord empty;
    BB_CHECK(empty.m_type.empty());
    BB_CHECK(empty.m_key.empty());
    BB_CHECK(empty.m_value.empty());
    CWalletRecord record("label", Bytes("k"), Bytes("v"));
    BB_CHECK_EQUAL_STR(record.m_type, "label");
    BB_CHECK(record.m_key == Bytes("k"));
    BB_CHECK(record.m_value == Bytes("v"));
}

BB_TEST(db_wallet_open_rejects_paths) {
    std::string dir;
    BB_CHECK(OpenTestEnv("db_wallet_names", dir));
    {
        CWalletDb db;
        BB_CHECK(!db.Open(""));
        BB_CHECK(!db.Open("../purse.dat"));
        BB_CHECK(!db.Open("sub/purse.dat"));
        BB_CHECK(!db.Open("/purse.dat"));
        BB_CHECK(!db.Open(".."));
        BB_CHECK(!db.Open("purse..dat"));
        BB_CHECK(!db.IsOpen());
        BB_CHECK(db.FileName().empty());

        BB_CHECK(db.Open(PURSE_FILE));
        BB_CHECK(db.IsOpen());
        BB_CHECK_EQUAL_STR(db.FileName(), PURSE_FILE);
        // The file is created inside the directory of the environment.
        BB_CHECK(FileExists(PathJoin(dir, PURSE_FILE)));
        db.Close();
    }
    CloseTestEnv(dir);
}

BB_TEST(db_wallet_record_operations) {
    std::string dir;
    BB_CHECK(OpenTestEnv("db_wallet_records", dir));
    {
        CWalletDb db;
        BB_CHECK(db.Open(PURSE_FILE));
        ByteVec got = Bytes("stale");
        ByteVec noKey;
        ByteVec noValue;

        BB_CHECK(!db.HasRecord("key", Bytes("a")));
        BB_CHECK(!db.ReadRecord("key", Bytes("a"), got));
        BB_CHECK(got.empty());
        BB_CHECK(db.EraseRecord("key", Bytes("a")));

        BB_CHECK(db.WriteRecord("key", Bytes("a"), Bytes("secret a")));
        BB_CHECK(db.HasRecord("key", Bytes("a")));
        BB_CHECK(db.ReadRecord("key", Bytes("a"), got));
        BB_CHECK(got == Bytes("secret a"));

        // The same key bytes under another type are another record.
        BB_CHECK(!db.HasRecord("label", Bytes("a")));
        BB_CHECK(db.WriteRecord("label", Bytes("a"), Bytes("savings")));
        BB_CHECK(db.ReadRecord("label", Bytes("a"), got));
        BB_CHECK(got == Bytes("savings"));
        BB_CHECK(db.ReadRecord("key", Bytes("a"), got));
        BB_CHECK(got == Bytes("secret a"));

        // Writing again replaces the value.
        BB_CHECK(db.WriteRecord("label", Bytes("a"), Bytes("rent")));
        BB_CHECK(db.ReadRecord("label", Bytes("a"), got));
        BB_CHECK(got == Bytes("rent"));

        // A record may have an empty key, an empty value, or both.
        BB_CHECK(db.WriteRecord("mkey", noKey, Bytes("master")));
        BB_CHECK(db.ReadRecord("mkey", noKey, got));
        BB_CHECK(got == Bytes("master"));
        BB_CHECK(db.WriteRecord("setting", Bytes("flag"), noValue));
        got = Bytes("stale");
        BB_CHECK(db.ReadRecord("setting", Bytes("flag"), got));
        BB_CHECK(got.empty());
        BB_CHECK(db.HasRecord("setting", Bytes("flag")));

        // The database key is the count-prefixed type and the raw key bytes.
        CDataStream rawKey;
        WriteVarString(rawKey, "key");
        rawKey.Write("a", 1);
        CDataStream rawValue;
        BB_CHECK(db.Read(rawKey, rawValue));
        BB_CHECK_EQUAL_STR(rawValue.ToString(), "secret a");

        // Type names: empty and over-long ones are refused, the longest
        // allowed one works.
        std::string longest(WALLET_RECORD_TYPE_MAX, 't');
        std::string tooLong(WALLET_RECORD_TYPE_MAX + 1, 't');
        BB_CHECK(!db.WriteRecord("", Bytes("a"), Bytes("v")));
        BB_CHECK(!db.WriteRecord(tooLong, Bytes("a"), Bytes("v")));
        BB_CHECK(!db.ReadRecord(tooLong, Bytes("a"), got));
        BB_CHECK(!db.HasRecord("", Bytes("a")));
        BB_CHECK(!db.EraseRecord("", Bytes("a")));
        BB_CHECK(db.WriteRecord(longest, Bytes("a"), Bytes("v")));
        BB_CHECK(db.HasRecord(longest, Bytes("a")));

        BB_CHECK(db.EraseRecord("key", Bytes("a")));
        BB_CHECK(!db.HasRecord("key", Bytes("a")));
        BB_CHECK(db.HasRecord("label", Bytes("a")));
        db.Close();
    }
    CloseTestEnv(dir);
}

BB_TEST(db_wallet_load_records) {
    std::string dir;
    BB_CHECK(OpenTestEnv("db_wallet_load", dir));
    {
        CWalletDb db;
        BB_CHECK(db.Open(PURSE_FILE));
        std::vector<CWalletRecord> records;
        records.push_back(CWalletRecord("old", Bytes("k"), Bytes("v")));
        BB_CHECK(db.LoadRecords(records));
        BB_CHECK(records.empty());

        ByteVec noKey;
        BB_CHECK(db.WriteRecord("label", Bytes("a"), Bytes("savings")));
        BB_CHECK(db.WriteRecord("key", Bytes("b"), Bytes("secret b")));
        BB_CHECK(db.WriteRecord("tx", Bytes("h"), Bytes("payment")));
        BB_CHECK(db.WriteRecord("key", Bytes("a"), Bytes("secret a")));
        BB_CHECK(db.WriteRecord("mkey", noKey, Bytes("master")));

        // A record whose key is not a count-prefixed type name is skipped:
        // the count byte promises more characters than the key holds.
        const unsigned char damagedKey[] = { 0x09, 'x' };
        CDataStream damaged(damagedKey, sizeof(damagedKey));
        CDataStream filler;
        filler << (uint32)1;
        BB_CHECK(db.Write(damaged, filler, true));

        BB_CHECK(db.LoadRecords(records));
        // Key order: the count byte of the type first (2, 3, 4, 5
        // characters), then the type text, then the key bytes.
        BB_CHECK(records.size() == 5);
        if (records.size() == 5) {
            BB_CHECK_EQUAL_STR(records[0].m_type, "tx");
            BB_CHECK(records[0].m_key == Bytes("h"));
            BB_CHECK(records[0].m_value == Bytes("payment"));
            BB_CHECK_EQUAL_STR(records[1].m_type, "key");
            BB_CHECK(records[1].m_key == Bytes("a"));
            BB_CHECK(records[1].m_value == Bytes("secret a"));
            BB_CHECK_EQUAL_STR(records[2].m_type, "key");
            BB_CHECK(records[2].m_key == Bytes("b"));
            BB_CHECK(records[2].m_value == Bytes("secret b"));
            BB_CHECK_EQUAL_STR(records[3].m_type, "mkey");
            BB_CHECK(records[3].m_key.empty());
            BB_CHECK(records[3].m_value == Bytes("master"));
            BB_CHECK_EQUAL_STR(records[4].m_type, "label");
            BB_CHECK(records[4].m_key == Bytes("a"));
            BB_CHECK(records[4].m_value == Bytes("savings"));
        }
        db.Close();
        BB_CHECK(!db.LoadRecords(records));
        BB_CHECK(records.empty());
    }
    GetDbEnv().Close();
    BB_CHECK(GetDbEnv().Open(dir));
    {
        // The records are still there after a restart of the environment.
        CWalletDb db;
        BB_CHECK(db.Open(PURSE_FILE));
        std::vector<CWalletRecord> records;
        BB_CHECK(db.LoadRecords(records));
        BB_CHECK(records.size() == 5);
        ByteVec got;
        BB_CHECK(db.ReadRecord("key", Bytes("b"), got));
        BB_CHECK(got == Bytes("secret b"));
        db.Close();
    }
    CloseTestEnv(dir);
}
// clarify Berkeley DB cursor scope on 32-bit builds
// reorder txmempool trim
// clean up CBlockLocator serialization on 32-bit builds
