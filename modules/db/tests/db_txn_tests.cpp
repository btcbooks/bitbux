#include "harness.h"

#include <string>

#include "core_data_stream.h"
#include "db_base.h"
#include "db_env.h"
#include "util_path.h"

namespace {

const char* const TEST_FILE = "txn_test.dat";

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

BB_TEST(db_txn_state_rules) {
    std::string dir;
    BB_CHECK(OpenTestEnv("db_txn_state", dir));
    {
        CDb db;
        BB_CHECK(db.OpenFile(TEST_FILE, true));
        BB_CHECK(!db.InTxn());
        BB_CHECK(db.NativeTxn() == NULL);
        // Nothing to finish yet.
        BB_CHECK(!db.TxnCommit());
        BB_CHECK(!db.TxnAbort());
        BB_CHECK(db.TxnBegin());
        BB_CHECK(db.InTxn());
        BB_CHECK(db.NativeTxn() != NULL);
        // Transactions on one handle do not nest.
        BB_CHECK(!db.TxnBegin());
        BB_CHECK(db.InTxn());
        BB_CHECK(db.TxnCommit());
        BB_CHECK(!db.InTxn());
        BB_CHECK(!db.TxnCommit());
        BB_CHECK(db.TxnBegin());
        BB_CHECK(db.TxnAbort());
        BB_CHECK(!db.InTxn());
        BB_CHECK(!db.TxnAbort());
        db.Close();
    }
    CloseTestEnv(dir);
}

BB_TEST(db_txn_commit_keeps_abort_drops) {
    std::string dir;
    BB_CHECK(OpenTestEnv("db_txn_visibility", dir));
    {
        CDb db;
        BB_CHECK(db.OpenFile(TEST_FILE, true));
        CDataStream keyBase;
        CDataStream keyDropped;
        CDataStream keyKept;
        CDataStream valueOld;
        CDataStream valueNew;
        CDataStream got;
        TextStream("base", keyBase);
        TextStream("dropped", keyDropped);
        TextStream("kept", keyKept);
        TextStream("old", valueOld);
        TextStream("new", valueNew);

        BB_CHECK(db.Write(keyBase, valueOld, true));

        // Rolled back: a new record, an overwrite and an erase all vanish.
        BB_CHECK(db.TxnBegin());
        BB_CHECK(db.Write(keyDropped, valueNew, true));
        BB_CHECK(db.Write(keyBase, valueNew, true));
        BB_CHECK(db.Exists(keyDropped));
        BB_CHECK(db.Read(keyBase, got));
        BB_CHECK_EQUAL_STR(got.ToString(), "new");
        BB_CHECK(db.TxnAbort());
        BB_CHECK(!db.Exists(keyDropped));
        BB_CHECK(db.Read(keyBase, got));
        BB_CHECK_EQUAL_STR(got.ToString(), "old");

        BB_CHECK(db.TxnBegin());
        BB_CHECK(db.Erase(keyBase));
        BB_CHECK(!db.Exists(keyBase));
        BB_CHECK(db.TxnAbort());
        BB_CHECK(db.Exists(keyBase));

        // Committed: the same kinds of change stay.
        BB_CHECK(db.TxnBegin());
        BB_CHECK(db.Write(keyKept, valueNew, false));
        BB_CHECK(db.Write(keyBase, valueNew, true));
        BB_CHECK(db.TxnCommit());
        BB_CHECK(db.Exists(keyKept));
        BB_CHECK(db.Read(keyBase, got));
        BB_CHECK_EQUAL_STR(got.ToString(), "new");

        BB_CHECK(db.TxnBegin());
        BB_CHECK(db.Erase(keyKept));
        BB_CHECK(db.TxnCommit());
        BB_CHECK(!db.Exists(keyKept));
        db.Close();
    }
    CloseTestEnv(dir);
}

BB_TEST(db_txn_close_rolls_back) {
    std::string dir;
    BB_CHECK(OpenTestEnv("db_txn_close", dir));
    CDataStream keyDone;
    CDataStream keyOpen;
    CDataStream value;
    TextStream("committed", keyDone);
    TextStream("left open", keyOpen);
    TextStream("v", value);
    {
        CDb db;
        BB_CHECK(db.OpenFile(TEST_FILE, true));
        BB_CHECK(db.Write(keyDone, value, true));
        BB_CHECK(db.TxnBegin());
        BB_CHECK(db.Write(keyOpen, value, true));
        // Closing with unfinished work discards that work.
        db.Close();
        BB_CHECK(!db.InTxn());
        BB_CHECK(!db.IsOpen());
    }
    {
        CDb db;
        BB_CHECK(db.OpenFile(TEST_FILE, false));
        BB_CHECK(db.Exists(keyDone));
        BB_CHECK(!db.Exists(keyOpen));
        db.Close();
    }
    CloseTestEnv(dir);
}
// tidy coin selection loop
// tighten addr relay
// tighten version message parse
// clean up Base58Check round trip
// optimize hd key derivation
// tidy compact block fill
// consolidate hd key derivation
// drop script cache
