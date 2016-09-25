#include "harness.h"

#include <string>
#include <vector>

#include "core_data_stream.h"
#include "core_limits.h"
#include "core_serialize.h"
#include "core_types.h"
#include "core_uint256.h"
#include "db_env.h"
#include "db_tx_db.h"
#include "util_path.h"

namespace {

const size_t DISK_TX_POS_BYTES = 12;
const unsigned char NULL_POS_BYTES[] = { 0xff, 0xff, 0xff, 0xff, 0, 0, 0, 0, 0, 0, 0, 0 };
const unsigned char SAMPLE_POS_BYTES[] = { 0x02, 0, 0, 0, 0x04, 0x03, 0x02, 0x01, 0xff, 0xff, 0xff, 0xff };
const int32 INDEX_FORMAT_VERSION = 1;
const int32 UNKNOWN_FORMAT_VERSION = 2;
const unsigned int MANY_OUTPUTS = 300;

bool OpenTestEnv(const char* tag, std::string& dir) {
    dir = TestTempDir(tag);
    SetDataDir(dir);
    return GetDbEnv().Open(dir);
}

void CloseTestEnv(const std::string& dir) {
    GetDbEnv().Close();
    TestRemoveDir(dir);
}

bool SameIndex(const CTxIndex& a, const CTxIndex& b) {
    if (a.m_pos != b.m_pos || a.m_height != b.m_height || a.m_spent.size() != b.m_spent.size()) {
        return false;
    }
    for (size_t i = 0; i < a.m_spent.size(); i++) {
        if (a.m_spent[i] != b.m_spent[i]) {
            return false;
        }
    }
    return true;
}

}

BB_TEST(db_tx_pos_null_and_compare) {
    CDiskTxPos pos;
    BB_CHECK(pos.IsNull());
    CDiskTxPos set(1, 2, 3);
    BB_CHECK(!set.IsNull());
    BB_CHECK(set.m_file == 1);
    BB_CHECK(set.m_blockPos == 2);
    BB_CHECK(set.m_txOffset == 3);
    BB_CHECK(set == CDiskTxPos(1, 2, 3));
    BB_CHECK(set != CDiskTxPos(0, 2, 3));
    BB_CHECK(set != CDiskTxPos(1, 0, 3));
    BB_CHECK(set != CDiskTxPos(1, 2, 0));
    BB_CHECK(set != pos);
    // File number 0 is a real file, not the null mark.
    BB_CHECK(!CDiskTxPos(0, 0, 0).IsNull());
    set.SetNull();
    BB_CHECK(set.IsNull());
    BB_CHECK(set == pos);
}

BB_TEST(db_tx_pos_serialization) {
    CDiskTxPos null;
    CDataStream s;
    s << null;
    BB_CHECK(s.Size() == DISK_TX_POS_BYTES);
    BB_CHECK(s.ToVector() == ByteVec(NULL_POS_BYTES, NULL_POS_BYTES + sizeof(NULL_POS_BYTES)));
    CDiskTxPos back(5, 6, 7);
    s >> back;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(back.IsNull());
    BB_CHECK(back == null);

    // Little-endian fields in the order file, block position, tx offset.
    CDiskTxPos sample(2, 0x01020304, 0xffffffff);
    CDataStream t;
    t << sample;
    BB_CHECK(t.ToVector() == ByteVec(SAMPLE_POS_BYTES, SAMPLE_POS_BYTES + sizeof(SAMPLE_POS_BYTES)));
    CDiskTxPos sampleBack;
    t >> sampleBack;
    BB_CHECK(t.Good());
    BB_CHECK(sampleBack == sample);

    // One byte short: the read fails and leaves the null position.
    CDataStream truncated(SAMPLE_POS_BYTES, sizeof(SAMPLE_POS_BYTES) - 1);
    CDiskTxPos bad(9, 9, 9);
    truncated >> bad;
    BB_CHECK(!truncated.Good());
    BB_CHECK(bad.IsNull());
}

BB_TEST(db_tx_index_round_trip) {
    CTxIndex empty;
    BB_CHECK(empty.IsNull());
    BB_CHECK(empty.m_spent.empty());

    CTxIndex index(CDiskTxPos(1, 100, 81), 7, 3);
    BB_CHECK(!index.IsNull());
    BB_CHECK(index.m_height == 7);
    BB_CHECK(index.m_spent.size() == 3);
    BB_CHECK(index.m_spent[0].IsNull());
    BB_CHECK(index.m_spent[2].IsNull());
    index.m_spent[1] = CDiskTxPos(2, 200, 90);

    CDataStream s;
    s << index;
    // version + position + height + one count byte + three positions
    BB_CHECK(s.Size() == 4 + DISK_TX_POS_BYTES + 4 + 1 + 3 * DISK_TX_POS_BYTES);
    CTxIndex back;
    s >> back;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(SameIndex(back, index));
    BB_CHECK(back.m_spent[0].IsNull());
    BB_CHECK(back.m_spent[1] == CDiskTxPos(2, 200, 90));

    // No outputs at all, and the null entry itself.
    CTxIndex none(CDiskTxPos(1, 2, 3), 0, 0);
    CDataStream n;
    n << none;
    CTxIndex noneBack(CDiskTxPos(4, 5, 6), 9, 2);
    n >> noneBack;
    BB_CHECK(n.Good());
    BB_CHECK(SameIndex(noneBack, none));
    BB_CHECK(noneBack.m_spent.empty());

    CDataStream e;
    e << empty;
    CTxIndex emptyBack(CDiskTxPos(4, 5, 6), 9, 2);
    e >> emptyBack;
    BB_CHECK(e.Good());
    BB_CHECK(emptyBack.IsNull());
    BB_CHECK(SameIndex(emptyBack, empty));

    // A count that needs the three-byte prefix.
    CTxIndex many(CDiskTxPos(3, 4, 5), 123456, MANY_OUTPUTS);
    many.m_spent[MANY_OUTPUTS - 1] = CDiskTxPos(6, 7, 8);
    CDataStream m;
    m << many;
    BB_CHECK(m.Size() == 4 + DISK_TX_POS_BYTES + 4 + 3 + MANY_OUTPUTS * DISK_TX_POS_BYTES);
    CTxIndex manyBack;
    m >> manyBack;
    BB_CHECK(m.Good());
    BB_CHECK(SameIndex(manyBack, many));

    index.SetNull();
    BB_CHECK(index.IsNull());
    BB_CHECK(index.m_spent.empty());
}

BB_TEST(db_tx_index_malformed) {
    CTxIndex index(CDiskTxPos(1, 100, 81), 7, 2);
    CDataStream full;
    full << index;
    ByteVec bytes = full.ToVector();

    // Every proper prefix of a record is rejected.
    for (size_t len = 0; len < bytes.size(); len++) {
        CDataStream cut;
        if (len > 0) {
            cut.Write(&bytes[0], len);
        }
        CTxIndex back(CDiskTxPos(4, 5, 6), 9, 1);
        cut >> back;
        BB_CHECK(!cut.Good());
        BB_CHECK(back.IsNull());
        BB_CHECK(back.m_spent.empty());
    }

    // Unknown format version.
    CDataStream other;
    other << UNKNOWN_FORMAT_VERSION;
    other << CDiskTxPos(1, 2, 3);
    other << (int32)5;
    WriteCompactSize(other, (uint64)0);
    CTxIndex back;
    other >> back;
    BB_CHECK(!other.Good());
    BB_CHECK(back.IsNull());

    // An output count just above the bound is refused, with or without
    // the data behind it.
    CDataStream huge;
    huge << INDEX_FORMAT_VERSION;
    huge << CDiskTxPos(1, 2, 3);
    huge << (int32)5;
    WriteCompactSize(huge, (uint64)MAX_TX_SIZE + 1);
    CTxIndex hugeBack;
    huge >> hugeBack;
    BB_CHECK(!huge.Good());
    BB_CHECK(hugeBack.IsNull());
    BB_CHECK(hugeBack.m_spent.empty());

    // A count that promises more positions than the record holds.
    CDataStream shortList;
    shortList << INDEX_FORMAT_VERSION;
    shortList << CDiskTxPos(1, 2, 3);
    shortList << (int32)5;
    WriteCompactSize(shortList, (uint64)2);
    shortList << CDiskTxPos(4, 5, 6);
    CTxIndex shortBack;
    shortList >> shortBack;
    BB_CHECK(!shortList.Good());
    BB_CHECK(shortBack.IsNull());
}

BB_TEST(db_tx_db_index_records) {
    std::string dir;
    BB_CHECK(OpenTestEnv("db_tx_db_records", dir));
    {
        CTxDb db;
        BB_CHECK(db.Open());
        BB_CHECK(db.IsOpen());
        BB_CHECK(IsDirectory(dir));
        uint256 hashA(1);
        uint256 hashB(2);
        CTxIndex got(CDiskTxPos(9, 9, 9), 9, 9);

        BB_CHECK(!db.ContainsTx(hashA));
        BB_CHECK(!db.ReadTxIndex(hashA, got));
        // A failed lookup hands back the null entry.
        BB_CHECK(got.IsNull());
        BB_CHECK(db.EraseTxIndex(hashA));

        CTxIndex indexA(CDiskTxPos(1, 8, 81), 10, 2);
        BB_CHECK(db.WriteTxIndex(hashA, indexA));
        BB_CHECK(db.ContainsTx(hashA));
        BB_CHECK(!db.ContainsTx(hashB));
        BB_CHECK(db.ReadTxIndex(hashA, got));
        BB_CHECK(SameIndex(got, indexA));

        // Marking an output spent replaces the record.
        indexA.m_spent[1] = CDiskTxPos(1, 300, 81);
        BB_CHECK(db.WriteTxIndex(hashA, indexA));
        BB_CHECK(db.ReadTxIndex(hashA, got));
        BB_CHECK(SameIndex(got, indexA));
        BB_CHECK(got.m_spent[0].IsNull());
        BB_CHECK(!got.m_spent[1].IsNull());

        // The record key is the count-prefixed text "tx" and the hash.
        CDataStream rawKey;
        WriteVarString(rawKey, "tx");
        rawKey << hashA;
        CDataStream rawValue;
        BB_CHECK(db.Read(rawKey, rawValue));
        CTxIndex rawIndex;
        rawValue >> rawIndex;
        BB_CHECK(rawValue.Good());
        BB_CHECK(SameIndex(rawIndex, indexA));

        // A damaged record reads as a failure, not as an entry.
        CDataStream keyB;
        WriteVarString(keyB, "tx");
        keyB << hashB;
        CDataStream damaged;
        damaged << (int32)1;
        BB_CHECK(db.Write(keyB, damaged, true));
        BB_CHECK(db.ContainsTx(hashB));
        BB_CHECK(!db.ReadTxIndex(hashB, got));
        BB_CHECK(got.IsNull());

        BB_CHECK(db.EraseTxIndex(hashA));
        BB_CHECK(!db.ContainsTx(hashA));
        BB_CHECK(!db.ReadTxIndex(hashA, got));
        db.Close();
    }
    CloseTestEnv(dir);
}

BB_TEST(db_tx_db_best_chain) {
    std::string dir;
    BB_CHECK(OpenTestEnv("db_tx_db_best", dir));
    uint256 first(0x1122334455667788ULL);
    uint256 second = Uint256FromHex("00000000000000000000000000000000000000000000000000000000000000ff");
    {
        CTxDb db;
        BB_CHECK(db.Open());
        uint256 got(77);
        BB_CHECK(!db.ReadBestChain(got));
        BB_CHECK(got.IsNull());
        BB_CHECK(db.WriteBestChain(first));
        BB_CHECK(db.ReadBestChain(got));
        BB_CHECK(got == first);

        // The record key is the count-prefixed text "bestchain".
        CDataStream rawKey;
        WriteVarString(rawKey, "bestchain");
        BB_CHECK(db.Exists(rawKey));

        // The tip and an index entry change together or not at all.
        uint256 txHash(5);
        BB_CHECK(db.TxnBegin());
        BB_CHECK(db.WriteBestChain(second));
        BB_CHECK(db.WriteTxIndex(txHash, CTxIndex(CDiskTxPos(1, 8, 81), 1, 1)));
        BB_CHECK(db.TxnAbort());
        BB_CHECK(db.ReadBestChain(got));
        BB_CHECK(got == first);
        BB_CHECK(!db.ContainsTx(txHash));

        BB_CHECK(db.TxnBegin());
        BB_CHECK(db.WriteBestChain(second));
        BB_CHECK(db.WriteTxIndex(txHash, CTxIndex(CDiskTxPos(1, 8, 81), 1, 1)));
        BB_CHECK(db.TxnCommit());
        db.Close();
    }
    GetDbEnv().Close();
    BB_CHECK(GetDbEnv().Open(dir));
    {
        // Both survive a restart of the environment.
        CTxDb db;
        BB_CHECK(db.Open());
        uint256 got;
        BB_CHECK(db.ReadBestChain(got));
        BB_CHECK(got == second);
        BB_CHECK(db.ContainsTx(uint256(5)));
        db.Close();
    }
    CloseTestEnv(dir);
}
// reorder shutdown sequence in the RPC path
// guard headers sync window
