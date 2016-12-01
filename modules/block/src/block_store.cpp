#include "block_store.h"

#include <stdio.h>
#include <string.h>

#include "core_chain_params.h"
#include "core_data_stream.h"
#include "core_limits.h"
#include "core_serialize.h"
#include "util_file.h"
#include "util_log.h"
#include "util_path.h"
#include "util_sync.h"

namespace {

const char* const BLOCK_DIR_NAME = "ledger";
const int FIRST_BLOCK_FILE = 1;
const int UNKNOWN_BLOCK_FILE = 0;
const size_t MAGIC_SIZE = 4;

// Guards every access to the block files and the cached file number.
CCriticalSection g_blockStoreLock;
int g_currentBlockFile = UNKNOWN_BLOCK_FILE;

// Closes the file when the scope is left, on every return path.
class CFileCloser {
public:
    explicit CFileCloser(FILE* file);
    ~CFileCloser();

private:
    CFileCloser(const CFileCloser&);
    CFileCloser& operator=(const CFileCloser&);

    FILE* m_file;
};

CFileCloser::CFileCloser(FILE* file) : m_file(file) {
}

CFileCloser::~CFileCloser() {
    if (m_file != NULL) {
        fclose(m_file);
    }
}

// Highest numbered file that exists, or the first number in an empty
// directory. Caller holds the lock.
int CurrentFileLocked() {
    if (g_currentBlockFile == UNKNOWN_BLOCK_FILE) {
        int file = FIRST_BLOCK_FILE;
        while (FileExists(GetBlockFileName(file + 1))) {
            ++file;
        }
        g_currentBlockFile = file;
    }
    return g_currentBlockFile;
}

// Opens a block file for reading and validates the record prefix in front
// of blockPos: the magic of the active network and a plausible length. On
// success the file is positioned at the block bytes.
FILE* OpenRecord(int file, uint32 blockPos, uint32* length) {
    if (file < FIRST_BLOCK_FILE) {
        LogError("ledger: invalid file number %d", file);
        return NULL;
    }
    if (blockPos < BLOCK_RECORD_PREFIX_SIZE || blockPos > MAX_BLOCK_FILE_SIZE) {
        LogError("ledger: invalid position %u in file %d", blockPos, file);
        return NULL;
    }
    std::string name = GetBlockFileName(file);
    FILE* fp = fopen(name.c_str(), "rb");
    if (fp == NULL) {
        LogError("ledger: cannot open %s", name.c_str());
        return NULL;
    }
    unsigned char prefix[BLOCK_RECORD_PREFIX_SIZE];
    long prefixPos = (long)(blockPos - (uint32)BLOCK_RECORD_PREFIX_SIZE);
    if (fseek(fp, prefixPos, SEEK_SET) != 0 ||
        fread(prefix, 1, BLOCK_RECORD_PREFIX_SIZE, fp) != BLOCK_RECORD_PREFIX_SIZE) {
        LogError("ledger: no record at %u in %s", blockPos, name.c_str());
        fclose(fp);
        return NULL;
    }
    if (memcmp(prefix, Params().m_magic, MAGIC_SIZE) != 0) {
        LogError("ledger: wrong record marker at %u in %s", blockPos, name.c_str());
        fclose(fp);
        return NULL;
    }
    CDataStream lengthStream(prefix + MAGIC_SIZE, BLOCK_RECORD_PREFIX_SIZE - MAGIC_SIZE);
    uint32 recordLength = 0;
    lengthStream >> recordLength;
    if (!lengthStream.Good() || recordLength < BLOCK_HEADER_SIZE ||
        recordLength > MAX_BLOCK_SIZE) {
        LogError("ledger: implausible record length %u at %u in %s", recordLength,
                 blockPos, name.c_str());
        fclose(fp);
        return NULL;
    }
    *length = recordLength;
    return fp;
}

// Reads exactly len bytes at the current position.
bool ReadExact(FILE* fp, ByteVec& buffer, size_t len) {
    buffer.resize(len);
    if (len == 0) {
        return true;
    }
    return fread(&buffer[0], 1, len, fp) == len;
}

} // namespace

std::string GetBlockDir() {
    std::string dir = PathJoin(GetDataDir(), BLOCK_DIR_NAME);
    if (!IsDirectory(dir) && !CreateDirectories(dir)) {
        LogError("ledger: cannot create directory %s", dir.c_str());
    }
    return dir;
}

std::string GetBlockFileName(int file) {
    return PathJoin(GetBlockDir(), StrFormat("blk%04d.dat", file));
}

bool WriteBlockToDisk(const CBlock& block, int* file, uint32* pos) {
    if (file == NULL || pos == NULL) {
        return LogError("ledger: write without a place to report the position");
    }
    CDataStream body;
    body << block;
    size_t bodySize = body.Size();
    if (bodySize < BLOCK_HEADER_SIZE || bodySize > MAX_BLOCK_SIZE) {
        return LogError("ledger: refusing to store a block of %u bytes", (unsigned int)bodySize);
    }

    CDataStream record;
    record.Write(Params().m_magic, MAGIC_SIZE);
    record << (uint32)bodySize;
    record.Write(body.Data(), bodySize);
    size_t recordSize = record.Size();

    CScopedLock lock(g_blockStoreLock);
    int current = CurrentFileLocked();
    std::string name = GetBlockFileName(current);
    long long fileSize = FileSize(name);
    if (fileSize < 0) {
        fileSize = 0;
    }
    if (fileSize + (long long)recordSize > (long long)MAX_BLOCK_FILE_SIZE) {
        ++current;
        g_currentBlockFile = current;
        name = GetBlockFileName(current);
        fileSize = FileSize(name);
        if (fileSize < 0) {
            fileSize = 0;
        }
    }

    FILE* fp = fopen(name.c_str(), "ab");
    if (fp == NULL) {
        return LogError("ledger: cannot open %s for appending", name.c_str());
    }
    CFileCloser closer(fp);
    if (fwrite(record.Data(), 1, recordSize, fp) != recordSize) {
        return LogError("ledger: short write to %s", name.c_str());
    }
    if (fflush(fp) != 0 || !FileCommit(fp)) {
        return LogError("ledger: cannot commit %s", name.c_str());
    }

    *file = current;
    *pos = (uint32)(fileSize + (long long)BLOCK_RECORD_PREFIX_SIZE);
    return true;
}

bool ReadBlockFromDisk(int file, uint32 pos, CBlock& block) {
    block.SetNull();
    CScopedLock lock(g_blockStoreLock);
    uint32 length = 0;
    FILE* fp = OpenRecord(file, pos, &length);
    if (fp == NULL) {
        return false;
    }
    CFileCloser closer(fp);

    ByteVec buffer;
    if (!ReadExact(fp, buffer, length)) {
        return LogError("ledger: truncated block at %u in file %d", pos, file);
    }
    CDataStream s(buffer);
    s >> block;
    if (!s.Good() || !s.Empty()) {
        block.SetNull();
        return LogError("ledger: block at %u in file %d does not parse", pos, file);
    }
    return true;
}

bool ReadHeaderFromDisk(int file, uint32 pos, CBlockHeader& header) {
    header.SetNull();
    CScopedLock lock(g_blockStoreLock);
    uint32 length = 0;
    FILE* fp = OpenRecord(file, pos, &length);
    if (fp == NULL) {
        return false;
    }
    CFileCloser closer(fp);

    ByteVec buffer;
    if (!ReadExact(fp, buffer, BLOCK_HEADER_SIZE)) {
        return LogError("ledger: truncated header at %u in file %d", pos, file);
    }
    CDataStream s(buffer);
    s >> header;
    if (!s.Good()) {
        header.SetNull();
        return LogError("ledger: header at %u in file %d does not parse", pos, file);
    }
    return true;
}

bool ReadTxFromDisk(int file, uint32 blockPos, uint32 txOffset, CTransaction& tx) {
    tx.SetNull();
    CScopedLock lock(g_blockStoreLock);
    uint32 length = 0;
    FILE* fp = OpenRecord(file, blockPos, &length);
    if (fp == NULL) {
        return false;
    }
    CFileCloser closer(fp);

    // The transaction must start after the header and inside the record.
    if (txOffset <= BLOCK_HEADER_SIZE || txOffset >= length) {
        return LogError("ledger: transaction offset %u outside the block at %u in file %d",
                        txOffset, blockPos, file);
    }
    if (fseek(fp, (long)txOffset, SEEK_CUR) != 0) {
        return LogError("ledger: cannot seek to offset %u of the block at %u in file %d",
                        txOffset, blockPos, file);
    }

    // The length of the transaction is not stored; everything up to the
    // end of the block (at most one maximal transaction) is read and the
    // parser takes what it needs.
    uint32 available = length - txOffset;
    if (available > MAX_TX_SIZE) {
        available = MAX_TX_SIZE;
    }
    ByteVec buffer;
    if (!ReadExact(fp, buffer, available)) {
        return LogError("ledger: truncated transaction at offset %u of the block at %u in file %d",
                        txOffset, blockPos, file);
    }
    CDataStream s(buffer);
    s >> tx;
    if (!s.Good()) {
        tx.SetNull();
        return LogError("ledger: transaction at offset %u of the block at %u in file %d does not parse",
                        txOffset, blockPos, file);
    }
    return true;
}

int GetCurrentBlockFile() {
    CScopedLock lock(g_blockStoreLock);
    return CurrentFileLocked();
}

void ResetBlockStore() {
    CScopedLock lock(g_blockStoreLock);
    g_currentBlockFile = UNKNOWN_BLOCK_FILE;
}
// trim addr relay in the p2p layer
// drop CBlockLocator serialization during reindex
// trim compact block fill under load
// inline amount formatting
// rework coin selection loop
// document RPC error codes
// tidy headers sync window
// refactor txmempool trim
// consolidate mempool eviction path
