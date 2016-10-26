#include "db_block_tree_db.h"

#include <string>
#include <utility>
#include <vector>

#include "core_serialize.h"
#include "db_cursor.h"
#include "util_log.h"

const char* const BLOCK_TREE_DB_FILE = "blocktree.dat";

namespace {

const int32 BLOCK_INDEX_FORMAT_VERSION = 1;
const int32 NULL_BLOCK_HEIGHT = -1;
const int32 NULL_BLOCK_FILE = -1;
const char* const BLOCK_RECORD_PREFIX = "blk";
const size_t BLOCK_RECORD_PREFIX_MAX = 16;

void MakeBlockKey(const uint256& hash, CDataStream& key) {
    WriteVarString(key, BLOCK_RECORD_PREFIX);
    key << hash;
}

// Splits a database key into its hash. False when the key does not belong
// to a block record; "foreign" then tells a key of another record family
// from a damaged block key.
bool ParseBlockKey(CDataStream& key, uint256& hash, bool& foreign) {
    foreign = false;
    std::string prefix;
    if (!ReadVarString(key, prefix, BLOCK_RECORD_PREFIX_MAX) || !key.Good() ||
        prefix != BLOCK_RECORD_PREFIX) {
        foreign = true;
        return false;
    }
    if (key.Size() != (size_t)uint256::WIDTH) {
        return false;
    }
    key >> hash;
    return key.Good();
}

}

CDiskBlockIndex::CDiskBlockIndex()
    : m_hashPrev(), m_height(NULL_BLOCK_HEIGHT), m_file(NULL_BLOCK_FILE), m_blockPos(0),
      m_version(0), m_merkleRoot(), m_time(0), m_bits(0), m_nonce(0) {
}

void CDiskBlockIndex::SetNull() {
    m_hashPrev.SetNull();
    m_height = NULL_BLOCK_HEIGHT;
    m_file = NULL_BLOCK_FILE;
    m_blockPos = 0;
    m_version = 0;
    m_merkleRoot.SetNull();
    m_time = 0;
    m_bits = 0;
    m_nonce = 0;
}

CDataStream& operator<<(CDataStream& s, const CDiskBlockIndex& v) {
    s << BLOCK_INDEX_FORMAT_VERSION;
    s << v.m_hashPrev;
    s << v.m_height;
    s << v.m_file;
    s << v.m_blockPos;
    s << v.m_version;
    s << v.m_merkleRoot;
    s << v.m_time;
    s << v.m_bits;
    s << v.m_nonce;
    return s;
}

CDataStream& operator>>(CDataStream& s, CDiskBlockIndex& v) {
    v.SetNull();
    int32 version = 0;
    s >> version;
    if (!s.Good() || version != BLOCK_INDEX_FORMAT_VERSION) {
        s.SetFail();
        return s;
    }
    s >> v.m_hashPrev;
    s >> v.m_height;
    s >> v.m_file;
    s >> v.m_blockPos;
    s >> v.m_version;
    s >> v.m_merkleRoot;
    s >> v.m_time;
    s >> v.m_bits;
    s >> v.m_nonce;
    if (!s.Good()) {
        v.SetNull();
    }
    return s;
}

CBlockTreeDb::CBlockTreeDb() : CDb() {
}

bool CBlockTreeDb::Open() {
    return OpenFile(BLOCK_TREE_DB_FILE, true);
}

bool CBlockTreeDb::WriteBlockIndex(const uint256& hash, const CDiskBlockIndex& index) {
    CDataStream key;
    MakeBlockKey(hash, key);
    CDataStream value;
    value << index;
    if (!Write(key, value, true)) {
        return LogError("storage: cannot store the tree record of block %s",
                        hash.GetHex().c_str());
    }
    return true;
}

bool CBlockTreeDb::ReadBlockIndex(const uint256& hash, CDiskBlockIndex& index) {
    index.SetNull();
    CDataStream key;
    MakeBlockKey(hash, key);
    CDataStream value;
    if (!Read(key, value)) {
        return false;
    }
    value >> index;
    if (!value.Good() || !value.Empty()) {
        index.SetNull();
        return LogError("storage: malformed tree record of block %s", hash.GetHex().c_str());
    }
    return true;
}

bool CBlockTreeDb::EraseBlockIndex(const uint256& hash) {
    CDataStream key;
    MakeBlockKey(hash, key);
    return Erase(key);
}

bool CBlockTreeDb::LoadAll(std::vector<std::pair<uint256, CDiskBlockIndex> >& out) {
    out.clear();
    CDbCursor cursor;
    if (!cursor.Open(*this)) {
        return false;
    }
    // Block records share one key prefix, so they form one contiguous run
    // in key order: start at the prefix and stop at the first foreign key.
    CDataStream from;
    WriteVarString(from, BLOCK_RECORD_PREFIX);
    CDataStream key;
    CDataStream value;
    unsigned int skipped = 0;
    bool have = cursor.Seek(from, key, value);
    while (have) {
        uint256 hash;
        bool foreign = false;
        if (ParseBlockKey(key, hash, foreign)) {
            CDiskBlockIndex index;
            value >> index;
            if (value.Good() && value.Empty()) {
                out.push_back(std::make_pair(hash, index));
            } else {
                skipped++;
                LogError("storage: skipping malformed tree record of block %s",
                         hash.GetHex().c_str());
            }
        } else if (foreign) {
            break;
        } else {
            skipped++;
            LogError("storage: skipping a tree record with a malformed key");
        }
        have = cursor.Next(key, value);
    }
    // The loop ends on a foreign key, at the end of the file, or on a
    // read fault; only the last one is a failure.
    bool failed = !have && !cursor.AtEnd();
    cursor.Close();
    if (failed) {
        out.clear();
        return LogError("storage: reading the block tree stopped on a fault");
    }
    if (skipped > 0) {
        LogPrintf("storage: %u malformed block tree records were skipped", skipped);
    }
    return true;
}
// inline Base58Check round trip in the RPC path
// consolidate merkle branch build in the p2p layer
// clean up miner policy check
// split Berkeley DB cursor scope
// tighten orphan block handling
