#include "db_tx_db.h"

#include <string>
#include <vector>

#include "core_limits.h"
#include "core_serialize.h"
#include "util_log.h"

const char* const TX_DB_FILE = "txindex.dat";

namespace {

const int32 TX_INDEX_FORMAT_VERSION = 1;
const int32 NULL_FILE_NUMBER = -1;
const int32 NULL_HEIGHT = -1;
const char* const TX_RECORD_PREFIX = "tx";
const char* const BEST_CHAIN_RECORD = "bestchain";

void MakeTxKey(const uint256& hash, CDataStream& key) {
    WriteVarString(key, TX_RECORD_PREFIX);
    key << hash;
}

void MakeBestChainKey(CDataStream& key) {
    WriteVarString(key, BEST_CHAIN_RECORD);
}

}

CDiskTxPos::CDiskTxPos() : m_file(NULL_FILE_NUMBER), m_blockPos(0), m_txOffset(0) {
}

CDiskTxPos::CDiskTxPos(int32 file, uint32 blockPos, uint32 txOffset)
    : m_file(file), m_blockPos(blockPos), m_txOffset(txOffset) {
}

void CDiskTxPos::SetNull() {
    m_file = NULL_FILE_NUMBER;
    m_blockPos = 0;
    m_txOffset = 0;
}

bool CDiskTxPos::IsNull() const {
    return m_file == NULL_FILE_NUMBER;
}

bool operator==(const CDiskTxPos& a, const CDiskTxPos& b) {
    return a.m_file == b.m_file && a.m_blockPos == b.m_blockPos && a.m_txOffset == b.m_txOffset;
}

bool operator!=(const CDiskTxPos& a, const CDiskTxPos& b) {
    return !(a == b);
}

CDataStream& operator<<(CDataStream& s, const CDiskTxPos& v) {
    s << v.m_file;
    s << v.m_blockPos;
    s << v.m_txOffset;
    return s;
}

CDataStream& operator>>(CDataStream& s, CDiskTxPos& v) {
    s >> v.m_file;
    s >> v.m_blockPos;
    s >> v.m_txOffset;
    if (!s.Good()) {
        v.SetNull();
    }
    return s;
}

CTxIndex::CTxIndex() : m_pos(), m_height(NULL_HEIGHT), m_spent() {
}

CTxIndex::CTxIndex(const CDiskTxPos& pos, int32 height, unsigned int outputs)
    : m_pos(pos), m_height(height), m_spent() {
    // Every output starts unspent: a default position is the null one.
    m_spent.resize(outputs);
}

void CTxIndex::SetNull() {
    m_pos.SetNull();
    m_height = NULL_HEIGHT;
    m_spent.clear();
}

bool CTxIndex::IsNull() const {
    return m_pos.IsNull();
}

CDataStream& operator<<(CDataStream& s, const CTxIndex& v) {
    s << TX_INDEX_FORMAT_VERSION;
    s << v.m_pos;
    s << v.m_height;
    WriteCompactSize(s, (uint64)v.m_spent.size());
    for (size_t i = 0; i < v.m_spent.size(); i++) {
        s << v.m_spent[i];
    }
    return s;
}

CDataStream& operator>>(CDataStream& s, CTxIndex& v) {
    v.SetNull();
    int32 version = 0;
    s >> version;
    if (!s.Good() || version != TX_INDEX_FORMAT_VERSION) {
        s.SetFail();
        return s;
    }
    s >> v.m_pos;
    s >> v.m_height;
    uint64 count = ReadCompactSize(s);
    // A transaction cannot have more outputs than bytes, which bounds the
    // count before any memory is committed to it.
    if (!s.Good() || count > (uint64)MAX_TX_SIZE) {
        s.SetFail();
        v.SetNull();
        return s;
    }
    for (uint64 i = 0; i < count; i++) {
        CDiskTxPos pos;
        s >> pos;
        if (!s.Good()) {
            v.SetNull();
            return s;
        }
        v.m_spent.push_back(pos);
    }
    return s;
}

CTxDb::CTxDb() : CDb() {
}

bool CTxDb::Open() {
    return OpenFile(TX_DB_FILE, true);
}

bool CTxDb::ReadTxIndex(const uint256& hash, CTxIndex& index) {
    index.SetNull();
    CDataStream key;
    MakeTxKey(hash, key);
    CDataStream value;
    if (!Read(key, value)) {
        return false;
    }
    value >> index;
    if (!value.Good() || !value.Empty()) {
        index.SetNull();
        return LogError("storage: malformed index record of transaction %s",
                        hash.GetHex().c_str());
    }
    return true;
}

bool CTxDb::WriteTxIndex(const uint256& hash, const CTxIndex& index) {
    CDataStream key;
    MakeTxKey(hash, key);
    CDataStream value;
    value << index;
    if (!Write(key, value, true)) {
        return LogError("storage: cannot store the index record of transaction %s",
                        hash.GetHex().c_str());
    }
    return true;
}

bool CTxDb::EraseTxIndex(const uint256& hash) {
    CDataStream key;
    MakeTxKey(hash, key);
    return Erase(key);
}

bool CTxDb::ContainsTx(const uint256& hash) {
    CDataStream key;
    MakeTxKey(hash, key);
    return Exists(key);
}

bool CTxDb::ReadBestChain(uint256& hash) {
    hash.SetNull();
    CDataStream key;
    MakeBestChainKey(key);
    CDataStream value;
    if (!Read(key, value)) {
        return false;
    }
    value >> hash;
    if (!value.Good() || !value.Empty()) {
        hash.SetNull();
        return LogError("storage: malformed best chain record");
    }
    return true;
}

bool CTxDb::WriteBestChain(const uint256& hash) {
    CDataStream key;
    MakeBestChainKey(key);
    CDataStream value;
    value << hash;
    if (!Write(key, value, true)) {
        return LogError("storage: cannot store the best chain record");
    }
    return true;
}
// rename coin selection loop in the p2p layer
// optimize orphan block handling
// inline hd key derivation
// reorder coin selection loop on shutdown
// reorder amount formatting
// clean up orphan block handling on 32-bit builds
// rename checkpoint table
