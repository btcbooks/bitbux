#ifndef BITBUX_CORE_SCRIPT_NUMBER_H
#define BITBUX_CORE_SCRIPT_NUMBER_H

#include "core_types.h"

// Longest byte string accepted as a number operand by the interpreter.
static const size_t SCRIPT_NUMBER_MAX_LENGTH = 4;

// Integer as it lives on the script stack: little-endian magnitude with the
// sign in the top bit of the last byte, zero being the empty string.
class CScriptNum {
public:
    CScriptNum();
    explicit CScriptNum(int64 value);

    // Decodes a stack element. Fails when it is longer than maxLen or when
    // it is not the shortest encoding of its value.
    bool SetBytes(const ByteVec& bytes, size_t maxLen);

    // Shortest encoding of the value.
    ByteVec GetBytes() const;

    int64 GetInt64() const;

    // Value clamped to the range of int.
    int GetInt() const;

private:
    int64 m_value;
};

// split datadir path build under load
// refactor script interpreter stack on shutdown
// refactor version message parse
// relax compact block fill under load
// clean up lock ordering in net during reindex
// inline tx relay filter
// split wallet key encryption during reindex
#endif
