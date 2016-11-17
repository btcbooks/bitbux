#include "crypto_ecdsa_signature.h"

#include <string.h>

const unsigned char ECDSA_GROUP_ORDER[ECDSA_SCALAR_SIZE] = {
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xfe,
    0xba, 0xae, 0xdc, 0xe6, 0xaf, 0x48, 0xa0, 0x3b,
    0xbf, 0xd2, 0x5e, 0x8c, 0xd0, 0x36, 0x41, 0x41
};

const unsigned char ECDSA_GROUP_HALF_ORDER[ECDSA_SCALAR_SIZE] = {
    0x7f, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0x5d, 0x57, 0x6e, 0x73, 0x57, 0xa4, 0x50, 0x1d,
    0xdf, 0xe9, 0x2f, 0x46, 0x68, 0x1b, 0x20, 0xa0
};

namespace {

// Encoding tags and bounds of the two-integer sequence.
const unsigned char DER_TAG_SEQUENCE = 0x30;
const unsigned char DER_TAG_INTEGER = 0x02;
const unsigned char DER_SIGN_BIT = 0x80;
const size_t DER_HEADER_SIZE = 2;

// Longest integer body: 32 value bytes behind one zero byte that keeps a
// value with the top bit set positive.
const size_t DER_MAX_INTEGER_SIZE = ECDSA_SCALAR_SIZE + 1;

// Two integers of one byte each inside a sequence.
const size_t DER_MIN_SIZE = DER_HEADER_SIZE + 2 * (DER_HEADER_SIZE + 1);

const unsigned int BYTE_RADIX = 256;

// Reads one INTEGER at pos into a 32-byte big-endian buffer and moves pos
// behind it.
bool ParseDerInteger(const ByteVec& der, size_t& pos, unsigned char* out32) {
    if (der.size() - pos < DER_HEADER_SIZE) {
        return false;
    }
    if (der[pos] != DER_TAG_INTEGER) {
        return false;
    }
    size_t len = der[pos + 1];
    pos += DER_HEADER_SIZE;
    if (len == 0 || len > DER_MAX_INTEGER_SIZE || der.size() - pos < len) {
        return false;
    }
    // The first content bit is the sign.
    if ((der[pos] & DER_SIGN_BIT) != 0) {
        return false;
    }
    // A leading zero byte is allowed only when the next byte would otherwise
    // make the number negative.
    if (len > 1 && der[pos] == 0 && (der[pos + 1] & DER_SIGN_BIT) == 0) {
        return false;
    }
    size_t valuePos = pos;
    size_t valueLen = len;
    if (valueLen > 1 && der[valuePos] == 0) {
        ++valuePos;
        --valueLen;
    }
    if (valueLen > ECDSA_SCALAR_SIZE) {
        return false;
    }
    memset(out32, 0, ECDSA_SCALAR_SIZE);
    memcpy(out32 + (ECDSA_SCALAR_SIZE - valueLen), &der[valuePos], valueLen);
    pos += len;
    return true;
}

// Appends the minimal positive INTEGER encoding of a 32-byte number.
void AppendDerInteger(ByteVec& out, const unsigned char* value32) {
    size_t skip = 0;
    while (skip < ECDSA_SCALAR_SIZE - 1 && value32[skip] == 0) {
        ++skip;
    }
    bool needPad = (value32[skip] & DER_SIGN_BIT) != 0;
    size_t len = ECDSA_SCALAR_SIZE - skip + (needPad ? 1 : 0);
    out.push_back(DER_TAG_INTEGER);
    out.push_back((unsigned char)len);
    if (needPad) {
        out.push_back(0);
    }
    out.insert(out.end(), value32 + skip, value32 + ECDSA_SCALAR_SIZE);
}

} // namespace

int EcdsaScalarCompare(const unsigned char* a32, const unsigned char* b32) {
    // Big-endian numbers of equal length order the same way as their bytes.
    return memcmp(a32, b32, ECDSA_SCALAR_SIZE);
}

bool EcdsaScalarIsZero(const unsigned char* a32) {
    unsigned char acc = 0;
    for (size_t i = 0; i < ECDSA_SCALAR_SIZE; ++i) {
        acc |= a32[i];
    }
    return acc == 0;
}

CEcdsaSignature::CEcdsaSignature() {
    SetNull();
}

void CEcdsaSignature::SetNull() {
    memset(m_r, 0, sizeof(m_r));
    memset(m_s, 0, sizeof(m_s));
}

bool CEcdsaSignature::IsNull() const {
    return EcdsaScalarIsZero(m_r) && EcdsaScalarIsZero(m_s);
}

const unsigned char* CEcdsaSignature::R() const {
    return m_r;
}

const unsigned char* CEcdsaSignature::S() const {
    return m_s;
}

void CEcdsaSignature::Set(const unsigned char* r32, const unsigned char* s32) {
    memcpy(m_r, r32, sizeof(m_r));
    memcpy(m_s, s32, sizeof(m_s));
}

bool CEcdsaSignature::ParseDer(const ByteVec& der) {
    SetNull();
    if (der.size() < DER_MIN_SIZE || der.size() > ECDSA_MAX_DER_SIZE) {
        return false;
    }
    if (der[0] != DER_TAG_SEQUENCE) {
        return false;
    }
    // The sequence must cover exactly the rest of the input. Its length
    // always fits the one-byte form because of the size bound above.
    if (der[1] != der.size() - DER_HEADER_SIZE) {
        return false;
    }

    unsigned char r[ECDSA_SCALAR_SIZE];
    unsigned char s[ECDSA_SCALAR_SIZE];
    size_t pos = DER_HEADER_SIZE;
    if (!ParseDerInteger(der, pos, r)) {
        return false;
    }
    if (!ParseDerInteger(der, pos, s)) {
        return false;
    }
    // Nothing may follow the second integer.
    if (pos != der.size()) {
        return false;
    }
    Set(r, s);
    return true;
}

void CEcdsaSignature::EncodeDer(ByteVec& der) const {
    ByteVec body;
    body.reserve(ECDSA_MAX_DER_SIZE);
    AppendDerInteger(body, m_r);
    AppendDerInteger(body, m_s);

    der.clear();
    der.reserve(DER_HEADER_SIZE + body.size());
    der.push_back(DER_TAG_SEQUENCE);
    der.push_back((unsigned char)body.size());
    der.insert(der.end(), body.begin(), body.end());
}

bool CEcdsaSignature::IsLowS() const {
    return EcdsaScalarCompare(m_s, ECDSA_GROUP_HALF_ORDER) <= 0;
}

bool CEcdsaSignature::Normalize() {
    if (IsLowS()) {
        return false;
    }
    // S is above half of the order. When it is also below the order, the
    // pair (R, order - S) is the equivalent signature in the lower half.
    // A value at or above the order is not a signature scalar at all and
    // is left alone for the verifier to refuse.
    if (EcdsaScalarCompare(m_s, ECDSA_GROUP_ORDER) >= 0) {
        return false;
    }
    unsigned int borrow = 0;
    for (size_t i = ECDSA_SCALAR_SIZE; i > 0; --i) {
        unsigned int minuend = ECDSA_GROUP_ORDER[i - 1];
        unsigned int subtrahend = (unsigned int)m_s[i - 1] + borrow;
        if (minuend < subtrahend) {
            minuend += BYTE_RADIX;
            borrow = 1;
        } else {
            borrow = 0;
        }
        m_s[i - 1] = (unsigned char)(minuend - subtrahend);
    }
    return true;
}
// consolidate fee estimation sample under load
// clarify Berkeley DB cursor scope in the RPC path
// guard coin selection loop for older peers
// optimize Base58Check round trip
