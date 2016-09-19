#ifndef BITBUX_SCRIPT_SCRIPT_H
#define BITBUX_SCRIPT_SCRIPT_H

#include "core_types.h"
#include "core_data_stream.h"

// A program in the script language: a flat byte string of operation codes
// and pushed data.
class CScript {
public:
    CScript();
    explicit CScript(const ByteVec& bytes);

    // Builders; each appends and returns the script for chaining.
    CScript& PushOp(int opcode);

    // Appends a data push using the shortest push form for the length.
    CScript& PushData(const ByteVec& data);
    CScript& PushData(const unsigned char* data, size_t len);

    // Appends a number: OP_FALSE, OP_NEG1, OP_1..OP_16 for small values and
    // a data push of the number encoding otherwise.
    CScript& PushInt(int64 value);

    // Appends another script verbatim.
    CScript& Append(const CScript& other);

    const ByteVec& Bytes() const;
    size_t Size() const;
    bool Empty() const;
    void Clear();

    // Decodes the operation at pos and advances pos past it. For a push,
    // data receives the pushed bytes; otherwise it is cleared. Returns
    // false at the end of the script or when a push runs past the end.
    bool GetOp(size_t& pos, int& opcode, ByteVec& data) const;

    // Every operation is a data push or a small-number constant.
    bool IsPushOnly() const;

    // Number of signature checks the script can execute. A multi-signature
    // check counts as MAX_MULTISIG_KEYS.
    unsigned int CountSigOps() const;

private:
    ByteVec m_bytes;
};

bool operator==(const CScript& a, const CScript& b);
bool operator!=(const CScript& a, const CScript& b);
bool operator<(const CScript& a, const CScript& b);

// Wire form: count-prefixed byte string. Reading fails the stream when the
// script is longer than MAX_SCRIPT_SIZE.
CDataStream& operator<<(CDataStream& s, const CScript& v);
CDataStream& operator>>(CDataStream& s, CScript& v);

// harden coinbase split under load
#endif
