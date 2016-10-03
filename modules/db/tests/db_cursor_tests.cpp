#include "harness.h"

#include <string>

#include "core_data_stream.h"
#include "db_base.h"
#include "db_cursor.h"
#include "db_env.h"
#include "util_path.h"

namespace {

const char* const TEST_FILE = "cursor_test.dat";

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

bool Put(CDb& db, const char* key, const char* value) {
    CDataStream k;
    CDataStream v;
    TextStream(key, k);
    TextStream(value, v);
    return db.Write(k, v, true);
}

}

BB_TEST(db_cursor_closed_and_empty) {
    std::string dir;
    BB_CHECK(OpenTestEnv("db_cursor_empty", dir));
    {
        CDb closedDb;
        CDbCursor cursor;
        CDataStream key;
        CDataStream value;
        CDataStream from;
        TextStream("a", from);
        BB_CHECK(!cursor.IsOpen());
        BB_CHECK(!cursor.Open(closedDb));
        BB_CHECK(!cursor.Next(key, value));
        // A failure that is not the end of the data does not claim to be it.
        BB_CHECK(!cursor.AtEnd());
        BB_CHECK(!cursor.Seek(from, key, value));
        BB_CHECK(!cursor.AtEnd());

        CDb db;
        BB_CHECK(db.OpenFile(TEST_FILE, true));
        BB_CHECK(cursor.Open(db));
        BB_CHECK(cursor.IsOpen());
        BB_CHECK(!cursor.Open(db));
        BB_CHECK(!cursor.Next(key, value));
        BB_CHECK(cursor.AtEnd());
        BB_CHECK(!cursor.Seek(from, key, value));
        BB_CHECK(cursor.AtEnd());
        cursor.Close();
        BB_CHECK(!cursor.IsOpen());
        cursor.Close();
        db.Close();
    }
    CloseTestEnv(dir);
}

BB_TEST(db_cursor_key_order) {
    std::string dir;
    BB_CHECK(OpenTestEnv("db_cursor_order", dir));
    {
        CDb db;
        BB_CHECK(db.OpenFile(TEST_FILE, true));
        // Written out of order on purpose; a prefix sorts before its extension.
        BB_CHECK(Put(db, "e", "5"));
        BB_CHECK(Put(db, "a", "1"));
        BB_CHECK(Put(db, "c", "3"));
        BB_CHECK(Put(db, "ab", "2"));

        CDbCursor cursor;
        CDataStream key;
        CDataStream value;
        std::string keys;
        std::string values;
        BB_CHECK(cursor.Open(db));
        while (cursor.Next(key, value)) {
            keys += key.ToString() + ",";
            values += value.ToString() + ",";
        }
        BB_CHECK(cursor.AtEnd());
        BB_CHECK_EQUAL_STR(keys, "a,ab,c,e,");
        BB_CHECK_EQUAL_STR(values, "1,2,3,5,");
        // Past the end the cursor keeps reporting the end.
        BB_CHECK(!cursor.Next(key, value));
        BB_CHECK(cursor.AtEnd());
        cursor.Close();
        db.Close();
    }
    CloseTestEnv(dir);
}

BB_TEST(db_cursor_seek_positions) {
    std::string dir;
    BB_CHECK(OpenTestEnv("db_cursor_seek", dir));
    {
        CDb db;
        BB_CHECK(db.OpenFile(TEST_FILE, true));
        BB_CHECK(Put(db, "a", "1"));
        BB_CHECK(Put(db, "c", "3"));
        BB_CHECK(Put(db, "e", "5"));

        CDbCursor cursor;
        CDataStream from;
        CDataStream key;
        CDataStream value;
        BB_CHECK(cursor.Open(db));

        // Between two keys: the next larger one is returned.
        TextStream("b", from);
        BB_CHECK(cursor.Seek(from, key, value));
        BB_CHECK_EQUAL_STR(key.ToString(), "c");
        BB_CHECK_EQUAL_STR(value.ToString(), "3");
        BB_CHECK(!cursor.AtEnd());
        BB_CHECK_EQUAL_STR(from.ToString(), "b");
        BB_CHECK(cursor.Next(key, value));
        BB_CHECK_EQUAL_STR(key.ToString(), "e");
        BB_CHECK(!cursor.Next(key, value));
        BB_CHECK(cursor.AtEnd());

        // Exactly on a key.
        TextStream("c", from);
        BB_CHECK(cursor.Seek(from, key, value));
        BB_CHECK_EQUAL_STR(key.ToString(), "c");
        BB_CHECK(!cursor.AtEnd());

        // Before the first key.
        TextStream("A", from);
        BB_CHECK(cursor.Seek(from, key, value));
        BB_CHECK_EQUAL_STR(key.ToString(), "a");
        BB_CHECK_EQUAL_STR(value.ToString(), "1");

        // The same stream may carry the start key in and the found key out.
        TextStream("d", key);
        BB_CHECK(cursor.Seek(key, key, value));
        BB_CHECK_EQUAL_STR(key.ToString(), "e");
        BB_CHECK_EQUAL_STR(value.ToString(), "5");

        // Beyond the last key.
        TextStream("f", from);
        BB_CHECK(!cursor.Seek(from, key, value));
        BB_CHECK(cursor.AtEnd());

        // A later successful seek clears the end mark.
        TextStream("a", from);
        BB_CHECK(cursor.Seek(from, key, value));
        BB_CHECK(!cursor.AtEnd());
        BB_CHECK_EQUAL_STR(key.ToString(), "a");
        cursor.Close();
        db.Close();
    }
    CloseTestEnv(dir);
}

BB_TEST(db_cursor_inside_transaction) {
    std::string dir;
    BB_CHECK(OpenTestEnv("db_cursor_txn", dir));
    {
        CDb db;
        BB_CHECK(db.OpenFile(TEST_FILE, true));
        BB_CHECK(Put(db, "a", "1"));
        BB_CHECK(db.TxnBegin());
        BB_CHECK(Put(db, "b", "2"));
        {
            // A cursor opened on the handle sees the pending record.
            CDbCursor cursor;
            CDataStream key;
            CDataStream value;
            std::string keys;
            BB_CHECK(cursor.Open(db));
            while (cursor.Next(key, value)) {
                keys += key.ToString();
            }
            BB_CHECK(cursor.AtEnd());
            BB_CHECK_EQUAL_STR(keys, "ab");
            cursor.Close();
        }
        BB_CHECK(db.TxnAbort());
        {
            CDbCursor cursor;
            CDataStream key;
            CDataStream value;
            std::string keys;
            BB_CHECK(cursor.Open(db));
            while (cursor.Next(key, value)) {
                keys += key.ToString();
            }
            BB_CHECK_EQUAL_STR(keys, "a");
            cursor.Close();
        }
        db.Close();
    }
    CloseTestEnv(dir);
}
// trim logging categories
// guard checkpoint table
// simplify Base58Check round trip
// consolidate lock ordering in net
