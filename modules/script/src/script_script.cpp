#include "script_script.h"

#include "core_limits.h"
#include "core_script_number.h"
#include "core_serialize.h"
#include "script_opcodes.h"

namespace {

// Widths of the length field that follows each explicit push opcode.
const size_t PUSHLEN1_FIELD_SIZE = 1;
const size_t PUSHLEN2_FIELD_SIZE = 2;
const size_t PUSHLEN4_FIELD_SIZE = 4;

// Largest payload each push form can describe.
const size_t PUSHLEN1_MAX = 0xff;
const size_t PUSHLEN2_MAX = 0xffff;

const unsigned int BITS_PER_BYTE = 8;
const unsigned int BYTE_MASK = 0xff;

// Range of values that have a one-byte constant opcode.
const int64 SMALL_INT_MIN = 1;
const int64 SMALL_INT_MAX = 16;

// Appends the low `width` bytes of a length, least significant first.
void AppendLength(ByteVec& bytes, size_t len, size_t width) {
    uint32 value = (uint32)len;
    for (size_t i = 0; i < width; i++) {
        bytes.push_back((unsigned char)(value & BYTE_MASK));
        value >>= BITS_PER_BYTE;
    }
}

// Width of the length field of a push opcode; zero for the direct pushes,
// whose opcode is the length itself.
size_t LengthFieldSize(int opcode) {
    if (opcode == OP_PUSHLEN1) {
        return PUSHLEN1_FIELD_SIZE;
    }
    if (opcode == OP_PUSHLEN2) {
        return PUSHLEN2_FIELD_SIZE;
    }
    if (opcode == OP_PUSHLEN4) {
        return PUSHLEN4_FIELD_SIZE;
    }
    return 0;
}

}

CScript::CScript() { }

CScript::CScript(const ByteVec& bytes) : m_bytes(bytes) { }

CScript& CScript::PushOp(int opcode) {
    m_bytes.push_back((unsigned char)(opcode & BYTE_MASK));
    return *this;
}

CScript& CScript::PushData(const ByteVec& data) {
    if (data.empty()) {
        return PushData(NULL, 0);
    }
    return PushData(&data[0], data.size());
}

CScript& CScript::PushData(const unsigned char* data, size_t len) {
    // The shortest form that can describe the length is always chosen, so
    // that equal data always yields equal script bytes.
    if (len <= (size_t)OP_PUSH_MAX_DIRECT) {
        m_bytes.push_back((unsigned char)len);
    } else if (len <= PUSHLEN1_MAX) {
        m_bytes.push_back((unsigned char)OP_PUSHLEN1);
        AppendLength(m_bytes, len, PUSHLEN1_FIELD_SIZE);
    } else if (len <= PUSHLEN2_MAX) {
        m_bytes.push_back((unsigned char)OP_PUSHLEN2);
        AppendLength(m_bytes, len, PUSHLEN2_FIELD_SIZE);
    } else {
        m_bytes.push_back((unsigned char)OP_PUSHLEN4);
        AppendLength(m_bytes, len, PUSHLEN4_FIELD_SIZE);
    }
    if (len > 0 && data != NULL) {
        m_bytes.insert(m_bytes.end(), data, data + len);
    }
    return *this;
}

CScript& CScript::PushInt(int64 value) {
    if (value == 0) {
        return PushOp(OP_FALSE);
    }
    if (value == -1) {
        return PushOp(OP_NEG1);
    }
    if (value >= SMALL_INT_MIN && value <= SMALL_INT_MAX) {
        return PushOp(OP_1 + (int)(value - SMALL_INT_MIN));
    }
    return PushData(CScriptNum(value).GetBytes());
}

CScript& CScript::Append(const CScript& other) {
    // Copied first: other may be this very script.
    ByteVec tail(other.m_bytes);
    m_bytes.insert(m_bytes.end(), tail.begin(), tail.end());
    return *this;
}

const ByteVec& CScript::Bytes() const {
    return m_bytes;
}

size_t CScript::Size() const {
    return m_bytes.size();
}

bool CScript::Empty() const {
    return m_bytes.empty();
}

void CScript::Clear() {
    m_bytes.clear();
}

bool CScript::GetOp(size_t& pos, int& opcode, ByteVec& data) const {
    data.clear();
    opcode = OP_INVALID;
    size_t size = m_bytes.size();
    if (pos >= size) {
        return false;
    }
    // Decoding works on a private cursor: pos moves only when the whole
    // operation is present, so a caller can tell a truncated push (pos
    // still inside the script) from the regular end.
    size_t cur = pos;
    int op = m_bytes[cur];
    cur++;
    if (op <= OP_PUSHLEN4) {
        size_t len = 0;
        size_t fieldSize = LengthFieldSize(op);
        if (fieldSize == 0) {
            len = (size_t)op;
        } else {
            if (size - cur < fieldSize) {
                return false;
            }
            for (size_t i = 0; i < fieldSize; i++) {
                len |= (size_t)m_bytes[cur + i] << (BITS_PER_BYTE * i);
            }
            cur += fieldSize;
        }
        if (size - cur < len) {
            return false;
        }
        data.assign(m_bytes.begin() + cur, m_bytes.begin() + cur + len);
        cur += len;
    }
    opcode = op;
    pos = cur;
    return true;
}

bool CScript::IsPushOnly() const {
    size_t pos = 0;
    int opcode = OP_INVALID;
    ByteVec data;
    while (pos < m_bytes.size()) {
        if (!GetOp(pos, opcode, data)) {
            return false;
        }
        if (opcode > OP_16) {
            return false;
        }
    }
    return true;
}

unsigned int CScript::CountSigOps() const {
    unsigned int count = 0;
    size_t pos = 0;
    int opcode = OP_INVALID;
    ByteVec data;
    // Counting stops at a truncated push: nothing after it can execute.
    while (GetOp(pos, opcode, data)) {
        if (opcode == OP_CHECKSIG || opcode == OP_CHECKSIGVERIFY) {
            count += 1;
        } else if (opcode == OP_CHECKMULTISIG || opcode == OP_CHECKMULTISIGVERIFY) {
            count += MAX_MULTISIG_KEYS;
        }
    }
    return count;
}

bool operator==(const CScript& a, const CScript& b) {
    return a.Bytes() == b.Bytes();
}

bool operator!=(const CScript& a, const CScript& b) {
    return !(a == b);
}

bool operator<(const CScript& a, const CScript& b) {
    return a.Bytes() < b.Bytes();
}

CDataStream& operator<<(CDataStream& s, const CScript& v) {
    WriteVarBytes(s, v.Bytes());
    return s;
}

CDataStream& operator>>(CDataStream& s, CScript& v) {
    ByteVec bytes;
    if (!ReadVarBytes(s, bytes, MAX_SCRIPT_SIZE) || !s.Good()) {
        s.SetFail();
        v.Clear();
        return s;
    }
    v = CScript(bytes);
    return s;
}
// reorder addr relay
// clean up Base58Check round trip
// clarify checkpoint table
// tidy amount formatting under load
// tighten version message parse for older peers
