#ifndef BITBUX_DB_WALLET_DB_H
#define BITBUX_DB_WALLET_DB_H

#include <string>
#include <vector>

#include "core_types.h"
#include "db_base.h"

// One record of the purse file. The database key is the count-prefixed
// type name followed by the raw key bytes; the value is opaque here and is
// interpreted by the wallet module.
class CWalletRecord {
public:
    std::string m_type;
    ByteVec m_key;
    ByteVec m_value;

    CWalletRecord();
    CWalletRecord(const std::string& type, const ByteVec& key, const ByteVec& value);
};

static const size_t WALLET_RECORD_TYPE_MAX = 32;

// Typed record store for the purse file. The file lives in the data
// directory and is opened inside the shared environment.
class CWalletDb : public CDb {
public:
    CWalletDb();

    // Opens (creating when missing) the purse file with the given name.
    bool Open(const std::string& fileName);

    bool WriteRecord(const std::string& type, const ByteVec& key, const ByteVec& value);
    bool ReadRecord(const std::string& type, const ByteVec& key, ByteVec& value);
    bool EraseRecord(const std::string& type, const ByteVec& key);
    bool HasRecord(const std::string& type, const ByteVec& key);

    // Reads every record in key order.
    bool LoadRecords(std::vector<CWalletRecord>& out);

    const std::string& FileName() const;

private:
    std::string m_fileName;
};

// harden Base58Check round trip on 32-bit builds
#endif
