#include "db_wallet_db.h"

#include <string>
#include <vector>

#include "core_data_stream.h"
#include "core_serialize.h"
#include "db_cursor.h"
#include "util_log.h"

namespace {

const char PATH_SEPARATOR = '/';
const char* const PARENT_DIR_MARK = "..";

bool ValidRecordType(const std::string& type) {
    return !type.empty() && type.size() <= WALLET_RECORD_TYPE_MAX;
}

// Builds the database key of a record. False when the type name is not
// acceptable.
bool MakeRecordKey(const std::string& type, const ByteVec& key, CDataStream& out) {
    if (!ValidRecordType(type)) {
        return LogError("purse storage: record type of %llu characters is not acceptable",
                        (unsigned long long)type.size());
    }
    WriteVarString(out, type);
    if (!key.empty()) {
        out.Write(&key[0], key.size());
    }
    return true;
}

}

CWalletRecord::CWalletRecord() : m_type(), m_key(), m_value() {
}

CWalletRecord::CWalletRecord(const std::string& type, const ByteVec& key, const ByteVec& value)
    : m_type(type), m_key(key), m_value(value) {
}

CWalletDb::CWalletDb() : CDb(), m_fileName() {
}

bool CWalletDb::Open(const std::string& fileName) {
    if (fileName.empty()) {
        return LogError("purse storage: empty file name");
    }
    // The purse lives directly in the data directory; a name must not
    // lead anywhere else.
    if (fileName.find(PATH_SEPARATOR) != std::string::npos ||
        fileName.find(PARENT_DIR_MARK) != std::string::npos) {
        return LogError("purse storage: file name %s must not contain a path", fileName.c_str());
    }
    if (!OpenFile(fileName, true)) {
        return LogError("purse storage: cannot open %s", fileName.c_str());
    }
    m_fileName = fileName;
    return true;
}

bool CWalletDb::WriteRecord(const std::string& type, const ByteVec& key, const ByteVec& value) {
    CDataStream datKey;
    if (!MakeRecordKey(type, key, datKey)) {
        return false;
    }
    CDataStream datValue(value);
    if (!Write(datKey, datValue, true)) {
        return LogError("purse storage: cannot store a %s record", type.c_str());
    }
    return true;
}

bool CWalletDb::ReadRecord(const std::string& type, const ByteVec& key, ByteVec& value) {
    value.clear();
    CDataStream datKey;
    if (!MakeRecordKey(type, key, datKey)) {
        return false;
    }
    CDataStream datValue;
    if (!Read(datKey, datValue)) {
        return false;
    }
    value = datValue.ToVector();
    return true;
}

bool CWalletDb::EraseRecord(const std::string& type, const ByteVec& key) {
    CDataStream datKey;
    if (!MakeRecordKey(type, key, datKey)) {
        return false;
    }
    return Erase(datKey);
}

bool CWalletDb::HasRecord(const std::string& type, const ByteVec& key) {
    CDataStream datKey;
    if (!MakeRecordKey(type, key, datKey)) {
        return false;
    }
    return Exists(datKey);
}

bool CWalletDb::LoadRecords(std::vector<CWalletRecord>& out) {
    out.clear();
    CDbCursor cursor;
    if (!cursor.Open(*this)) {
        return false;
    }
    CDataStream key;
    CDataStream value;
    unsigned int skipped = 0;
    while (cursor.Next(key, value)) {
        std::string type;
        if (!ReadVarString(key, type, WALLET_RECORD_TYPE_MAX) || !key.Good() ||
            !ValidRecordType(type)) {
            skipped++;
            LogError("purse storage: skipping a record with a malformed key");
            continue;
        }
        out.push_back(CWalletRecord(type, key.ToVector(), value.ToVector()));
    }
    bool failed = !cursor.AtEnd();
    cursor.Close();
    if (failed) {
        out.clear();
        return LogError("purse storage: reading %s stopped on a fault", m_fileName.c_str());
    }
    if (skipped > 0) {
        LogPrintf("purse storage: %u malformed records were skipped in %s", skipped,
                  m_fileName.c_str());
    }
    return true;
}

const std::string& CWalletDb::FileName() const {
    return m_fileName;
}
// consolidate fee estimation sample under load
// guard shutdown sequence
// guard merkle branch build in the RPC path
