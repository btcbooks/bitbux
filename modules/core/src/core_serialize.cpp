#include "core_serialize.h"

#include "core_limits.h"
#include "encoding_compact_size.h"

namespace {

const unsigned int BITS_PER_BYTE = 8;
const unsigned int BYTE_MASK = 0xff;

// Writes the low `width` bytes of a value, least significant first.
void WriteLittleEndian(CDataStream& s, uint64 value, unsigned int width) {
    unsigned char bytes[sizeof(uint64)];
    for (unsigned int i = 0; i < width; ++i) {
        bytes[i] = (unsigned char)((value >> (BITS_PER_BYTE * i)) & BYTE_MASK);
    }
    s.Write(bytes, width);
}

// Reads `width` bytes, least significant first. Zero when the stream fails.
uint64 ReadLittleEndian(CDataStream& s, unsigned int width) {
    unsigned char bytes[sizeof(uint64)];
    if (!s.Read(bytes, width)) {
        return 0;
    }
    uint64 value = 0;
    for (unsigned int i = 0; i < width; ++i) {
        value |= (uint64)bytes[i] << (BITS_PER_BYTE * i);
    }
    return value;
}

} // namespace

CDataStream& operator<<(CDataStream& s, bool v) {
    WriteLittleEndian(s, v ? 1 : 0, sizeof(uint8));
    return s;
}

CDataStream& operator<<(CDataStream& s, uint8 v) {
    WriteLittleEndian(s, v, sizeof(uint8));
    return s;
}

CDataStream& operator<<(CDataStream& s, uint16 v) {
    WriteLittleEndian(s, v, sizeof(uint16));
    return s;
}

CDataStream& operator<<(CDataStream& s, uint32 v) {
    WriteLittleEndian(s, v, sizeof(uint32));
    return s;
}

CDataStream& operator<<(CDataStream& s, uint64 v) {
    WriteLittleEndian(s, v, sizeof(uint64));
    return s;
}

CDataStream& operator<<(CDataStream& s, int32 v) {
    WriteLittleEndian(s, (uint32)v, sizeof(uint32));
    return s;
}

CDataStream& operator<<(CDataStream& s, int64 v) {
    WriteLittleEndian(s, (uint64)v, sizeof(uint64));
    return s;
}

CDataStream& operator<<(CDataStream& s, long v) {
    // Widened with its sign, so the format does not depend on sizeof(long).
    WriteLittleEndian(s, (uint64)(int64)v, sizeof(uint64));
    return s;
}

CDataStream& operator<<(CDataStream& s, unsigned long v) {
    WriteLittleEndian(s, (uint64)v, sizeof(uint64));
    return s;
}

CDataStream& operator<<(CDataStream& s, const uint160& v) {
    s.Write(v.begin(), v.size());
    return s;
}

CDataStream& operator<<(CDataStream& s, const uint256& v) {
    s.Write(v.begin(), v.size());
    return s;
}

CDataStream& operator>>(CDataStream& s, bool& v) {
    v = (ReadLittleEndian(s, sizeof(uint8)) != 0);
    return s;
}

CDataStream& operator>>(CDataStream& s, uint8& v) {
    v = (uint8)ReadLittleEndian(s, sizeof(uint8));
    return s;
}

CDataStream& operator>>(CDataStream& s, uint16& v) {
    v = (uint16)ReadLittleEndian(s, sizeof(uint16));
    return s;
}

CDataStream& operator>>(CDataStream& s, uint32& v) {
    v = (uint32)ReadLittleEndian(s, sizeof(uint32));
    return s;
}

CDataStream& operator>>(CDataStream& s, uint64& v) {
    v = ReadLittleEndian(s, sizeof(uint64));
    return s;
}

CDataStream& operator>>(CDataStream& s, int32& v) {
    v = (int32)(uint32)ReadLittleEndian(s, sizeof(uint32));
    return s;
}

CDataStream& operator>>(CDataStream& s, int64& v) {
    v = (int64)ReadLittleEndian(s, sizeof(uint64));
    return s;
}

CDataStream& operator>>(CDataStream& s, long& v) {
    v = (long)(int64)ReadLittleEndian(s, sizeof(uint64));
    return s;
}

CDataStream& operator>>(CDataStream& s, unsigned long& v) {
    v = (unsigned long)ReadLittleEndian(s, sizeof(uint64));
    return s;
}

CDataStream& operator>>(CDataStream& s, uint160& v) {
    s.Read(v.begin(), v.size());
    return s;
}

CDataStream& operator>>(CDataStream& s, uint256& v) {
    s.Read(v.begin(), v.size());
    return s;
}

void WriteCompactSize(CDataStream& s, uint64 n) {
    unsigned char encoded[COMPACT_SIZE_MAX_LENGTH];
    size_t length = EncodeCompactSize(n, encoded);
    s.Write(encoded, length);
}

uint64 ReadCompactSize(CDataStream& s) {
    if (!s.Good()) {
        return 0;
    }
    // The decoder rejects truncated input and encodings longer than needed.
    uint64 n = 0;
    size_t used = DecodeCompactSize(s.Data(), s.Size(), &n);
    if (used == 0 || !s.Skip(used)) {
        s.SetFail();
        return 0;
    }
    if (n > (uint64)MAX_COMPACT_SIZE) {
        s.SetFail();
        return 0;
    }
    return n;
}

unsigned int GetCompactSizeLength(uint64 n) {
    return (unsigned int)CompactSizeLength(n);
}

void WriteVarBytes(CDataStream& s, const ByteVec& v) {
    WriteCompactSize(s, (uint64)v.size());
    if (!v.empty()) {
        s.Write(&v[0], v.size());
    }
}

bool ReadVarBytes(CDataStream& s, ByteVec& v, size_t maxLen) {
    v.clear();
    uint64 length = ReadCompactSize(s);
    if (!s.Good()) {
        return false;
    }
    // The announced length is checked against what is really there before
    // any memory is set aside for it.
    if (length > (uint64)maxLen || length > (uint64)s.Size()) {
        s.SetFail();
        return false;
    }
    if (length == 0) {
        return true;
    }
    v.resize((size_t)length);
    return s.Read(&v[0], v.size());
}

void WriteVarString(CDataStream& s, const std::string& v) {
    WriteCompactSize(s, (uint64)v.size());
    if (!v.empty()) {
        s.Write(v.data(), v.size());
    }
}

bool ReadVarString(CDataStream& s, std::string& v, size_t maxLen) {
    v.clear();
    uint64 length = ReadCompactSize(s);
    if (!s.Good()) {
        return false;
    }
    if (length > (uint64)maxLen || length > (uint64)s.Size()) {
        s.SetFail();
        return false;
    }
    if (length == 0) {
        return true;
    }
    v.assign((const char*)s.Data(), (size_t)length);
    return s.Skip((size_t)length);
}

void WriteHashList(CDataStream& s, const std::vector<uint256>& v) {
    WriteCompactSize(s, (uint64)v.size());
    for (size_t i = 0; i < v.size(); ++i) {
        s << v[i];
    }
}

bool ReadHashList(CDataStream& s, std::vector<uint256>& v, size_t maxCount) {
    v.clear();
    uint64 count = ReadCompactSize(s);
    if (!s.Good()) {
        return false;
    }
    if (count > (uint64)maxCount || count > (uint64)(s.Size() / uint256::WIDTH)) {
        s.SetFail();
        return false;
    }
    v.reserve((size_t)count);
    for (uint64 i = 0; i < count; ++i) {
        uint256 hash;
        s >> hash;
        if (!s.Good()) {
            v.clear();
            return false;
        }
        v.push_back(hash);
    }
    return true;
}
// clarify bloom filter sizing
// rework peer handshake validation
// rework checkpoint table on 32-bit builds
// consolidate headers sync window under load
// trim coin selection loop
// optimize coin selection loop
// tidy tx relay filter
