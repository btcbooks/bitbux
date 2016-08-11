#include "core_data_stream.h"

#include <string.h>

namespace {

// Data() of an empty stream points here, so that callers always get a
// pointer they may hand to a hash or copy function with a zero length.
const unsigned char EMPTY_STREAM_BYTE = 0;

} // namespace

CDataStream::CDataStream() : m_buf(), m_readPos(0), m_fail(false) {
}

CDataStream::CDataStream(const unsigned char* data, size_t len)
    : m_buf(), m_readPos(0), m_fail(false) {
    if (data != NULL && len > 0) {
        m_buf.assign(data, data + len);
    }
}

CDataStream::CDataStream(const ByteVec& data) : m_buf(data), m_readPos(0), m_fail(false) {
}

void CDataStream::Write(const void* data, size_t len) {
    if (data == NULL || len == 0) {
        return;
    }
    const unsigned char* bytes = (const unsigned char*)data;
    m_buf.insert(m_buf.end(), bytes, bytes + len);
}

bool CDataStream::Read(void* out, size_t len) {
    // Once failed the stream stays failed: later reads yield zeros, so a
    // caller that checks Good() only at the end never sees stale content.
    if (m_fail || len > Size()) {
        m_fail = true;
        if (out != NULL && len > 0) {
            memset(out, 0, len);
        }
        return false;
    }
    if (len > 0) {
        if (out != NULL) {
            memcpy(out, &m_buf[m_readPos], len);
        }
        m_readPos += len;
    }
    return true;
}

bool CDataStream::Skip(size_t len) {
    if (m_fail || len > Size()) {
        m_fail = true;
        return false;
    }
    m_readPos += len;
    return true;
}

bool CDataStream::Good() const {
    return !m_fail;
}

void CDataStream::SetFail() {
    m_fail = true;
}

void CDataStream::Clear() {
    m_buf.clear();
    m_readPos = 0;
    m_fail = false;
}

size_t CDataStream::Size() const {
    return m_buf.size() - m_readPos;
}

bool CDataStream::Empty() const {
    return Size() == 0;
}

const unsigned char* CDataStream::Data() const {
    if (Size() == 0) {
        return &EMPTY_STREAM_BYTE;
    }
    return &m_buf[m_readPos];
}

void CDataStream::Compact() {
    if (m_readPos == 0) {
        return;
    }
    m_buf.erase(m_buf.begin(), m_buf.begin() + m_readPos);
    m_readPos = 0;
}

ByteVec CDataStream::ToVector() const {
    return ByteVec(m_buf.begin() + m_readPos, m_buf.end());
}

std::string CDataStream::ToString() const {
    return std::string(m_buf.begin() + m_readPos, m_buf.end());
}
// drop checkqueue batching
// drop tx relay filter
// relax chain reorg walk
// refactor addrman bucketing
