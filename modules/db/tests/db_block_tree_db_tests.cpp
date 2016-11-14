#include "harness.h"

#include <string>
#include <utility>
#include <vector>

#include "core_data_stream.h"
#include "core_serialize.h"
#include "core_types.h"
#include "core_uint256.h"
#include "db_block_tree_db.h"
#include "db_env.h"
#include "util_path.h"

namespace {

// version, previous hash, height, file, position, header version, Merkle
// root, time, bits, nonce
const size_t DISK_BLOCK_INDEX_BYTES = 4 + 32 + 4 + 4 + 4 + 4 + 32 + 4 + 4 + 4;
const int32 UNKNOWN_FORMAT_VERSION = 2;

bool OpenTestEnv(const char* tag, std::string& dir) {
    dir = TestTempDir(tag);
    SetDataDir(dir);
    return GetDbEnv().Open(dir);
}

void CloseTestEnv(const std::string& dir) {
    GetDbEnv().Close();
    TestRemoveDir(dir);
}

CDiskBlockIndex MakeIndex(unsigned int seed) {
    CDiskBlockIndex index;
    index.m_hashPrev = uint256((uint64)seed + 1000);
    index.m_height = (int32)seed;
    index.m_file = 1;
    index.m_blockPos = seed * 100 + 8;
    index.m_version = 1;
    index.m_merkleRoot = uint256((uint64)seed + 2000);
    index.m_time = 1700000000 + seed;
    index.m_bits = 0x207fffff;
    index.m_nonce = seed * 7;
    return index;
}

bool SameIndex(const CDiskBlockIndex& a, const CDiskBlockIndex& b) {
    return a.m_hashPrev == b.m_hashPrev && a.m_height == b.m_height && a.m_file == b.m_file &&
           a.m_blockPos == b.m_blockPos && a.m_version == b.m_version &&
           a.m_merkleRoot == b.m_merkleRoot && a.m_time == b.m_time && a.m_bits == b.m_bits &&
           a.m_nonce == b.m_nonce;
}

}

BB_TEST(db_block_index_round_trip) {
    CDiskBlockIndex index = MakeIndex(42);
    CDataStream s;
    s << index;
    BB_CHECK(s.Size() == DISK_BLOCK_INDEX_BYTES);
    CDiskBlockIndex back;
    s >> back;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(SameIndex(back, index));

    // Extreme field values survive unchanged.
    CDiskBlockIndex edge;
    edge.m_hashPrev = Uint256FromHex("ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff");
    edge.m_height = 0x7fffffff;
    edge.m_file = -1;
    edge.m_blockPos = 0xffffffff;
    edge.m_version = -2;
    edge.m_merkleRoot = uint256(1);
    edge.m_time = 0xffffffff;
    edge.m_bits = 0;
    edge.m_nonce = 0xfffffffe;
    CDataStream e;
    e << edge;
    CDiskBlockIndex edgeBack;
    e >> edgeBack;
    BB_CHECK(e.Good());
    BB_CHECK(SameIndex(edgeBack, edge));

    // The null form round-trips as well and equals a fresh object.
    CDiskBlockIndex null;
    index.SetNull();
    BB_CHECK(SameIndex(index, null));
    BB_CHECK(null.m_hashPrev.IsNull());
    BB_CHECK(null.m_merkleRoot.IsNull());
    CDataStream n;
    n << null;
    CDiskBlockIndex nullBack = MakeIndex(1);
    n >> nullBack;
    BB_CHECK(n.Good());
    BB_CHECK(SameIndex(nullBack, null));
}

BB_TEST(db_block_index_malformed) {
    CDiskBlockIndex index = MakeIndex(3);
    CDataStream full;
    full << index;
    ByteVec bytes = full.ToVector();
    CDiskBlockIndex null;

    // Every proper prefix of a record is rejected and leaves the null form.
    for (size_t len = 0; len < bytes.size(); len++) {
        CDataStream cut;
        if (len > 0) {
            cut.Write(&bytes[0], len);
        }
        CDiskBlockIndex back = MakeIndex(9);
        cut >> back;
        BB_CHECK(!cut.Good());
        BB_CHECK(SameIndex(back, null));
    }

    // Same length, unknown format version.
    ByteVec other(bytes);
    other[0] = (unsigned char)UNKNOWN_FORMAT_VERSION;
    CDataStream o(other);
    CDiskBlockIndex back = MakeIndex(9);
    o >> back;
    BB_CHECK(!o.Good());
    BB_CHECK(SameIndex(back, null));
}

BB_TEST(db_block_tree_records) {
    std::string dir;
    BB_CHECK(OpenTestEnv("db_block_tree_records", dir));
    {
        CBlockTreeDb db;
        BB_CHECK(db.Open());
        uint256 hash(11);
        CDiskBlockIndex got = MakeIndex(9);
        CDiskBlockIndex null;

        BB_CHECK(!db.ReadBlockIndex(hash, got));
        BB_CHECK(SameIndex(got, null));
        BB_CHECK(db.EraseBlockIndex(hash));

        CDiskBlockIndex index = MakeIndex(11);
        BB_CHECK(db.WriteBlockIndex(hash, index));
        BB_CHECK(db.ReadBlockIndex(hash, got));
        BB_CHECK(SameIndex(got, index));

        // Writing again replaces the record.
        index.m_blockPos = 4242;
        BB_CHECK(db.WriteBlockIndex(hash, index));
        BB_CHECK(db.ReadBlockIndex(hash, got));
        BB_CHECK(got.m_blockPos == 4242);

        // The record key is the count-prefixed text "blk" and the hash.
        CDataStream rawKey;
        WriteVarString(rawKey, "blk");
        rawKey << hash;
        BB_CHECK(db.Exists(rawKey));

        BB_CHECK(db.EraseBlockIndex(hash));
        BB_CHECK(!db.Exists(rawKey));
        BB_CHECK(!db.ReadBlockIndex(hash, got));
        db.Close();
    }
    CloseTestEnv(dir);
}

BB_TEST(db_block_tree_load_all) {
    std::string dir;
    BB_CHECK(OpenTestEnv("db_block_tree_load", dir));
    {
        CBlockTreeDb db;
        BB_CHECK(db.Open());
        std::vector<std::pair<uint256, CDiskBlockIndex> > all;
        all.push_back(std::make_pair(uint256(99), MakeIndex(99)));

        // An empty file yields an empty list and clears the output.
        BB_CHECK(db.LoadAll(all));
        BB_CHECK(all.empty());

        // Written out of order; the low byte of the hash leads the key.
        BB_CHECK(db.WriteBlockIndex(uint256(3), MakeIndex(3)));
        BB_CHECK(db.WriteBlockIndex(uint256(1), MakeIndex(1)));
        BB_CHECK(db.WriteBlockIndex(uint256(2), MakeIndex(2)));

        // Records of other families before and after the block records.
        CDataStream before;
        CDataStream after;
        CDataStream filler;
        WriteVarString(before, "aaa");
        before << uint256(1);
        WriteVarString(after, "zzzz");
        after << uint256(1);
        filler << (uint32)7;
        BB_CHECK(db.Write(before, filler, true));
        BB_CHECK(db.Write(after, filler, true));

        // A block record with a damaged value and one with a short key.
        CDataStream damagedKey;
        WriteVarString(damagedKey, "blk");
        damagedKey << uint256(4);
        BB_CHECK(db.Write(damagedKey, filler, true));
        CDataStream shortKey;
        WriteVarString(shortKey, "blk");
        shortKey << (uint8)5;
        CDataStream good;
        good << MakeIndex(5);
        BB_CHECK(db.Write(shortKey, good, true));

        BB_CHECK(db.LoadAll(all));
        BB_CHECK(all.size() == 3);
        if (all.size() == 3) {
            BB_CHECK(all[0].first == uint256(1));
            BB_CHECK(all[1].first == uint256(2));
            BB_CHECK(all[2].first == uint256(3));
            BB_CHECK(SameIndex(all[0].second, MakeIndex(1)));
            BB_CHECK(SameIndex(all[1].second, MakeIndex(2)));
            BB_CHECK(SameIndex(all[2].second, MakeIndex(3)));
        }

        // Inside a transaction the pending records are listed too.
        BB_CHECK(db.TxnBegin());
        BB_CHECK(db.WriteBlockIndex(uint256(6), MakeIndex(6)));
        BB_CHECK(db.LoadAll(all));
        BB_CHECK(all.size() == 4);
        BB_CHECK(db.TxnAbort());
        BB_CHECK(db.LoadAll(all));
        BB_CHECK(all.size() == 3);
        db.Close();

        // A closed handle cannot be listed.
        BB_CHECK(!db.LoadAll(all));
        BB_CHECK(all.empty());
    }
    CloseTestEnv(dir);
}
// clarify compact block fill
// tighten amount formatting
