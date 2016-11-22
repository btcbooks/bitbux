#ifndef BITBUX_CORE_DATA_STREAM_H
#define BITBUX_CORE_DATA_STREAM_H

#include <string>

#include "core_types.h"

// Byte buffer with a read cursor. Writes append at the end, reads consume
// from the cursor. No exceptions: a read past the end marks the stream as
// failed, fills the destination with zeros and returns false. Callers check
// Good() once after a sequence of reads.
class CDataStream {
public:
    CDataStream();
    CDataStream(const unsigned char* data, size_t len);
    explicit CDataStream(const ByteVec& data);

    // Appends len bytes.
    void Write(const void* data, size_t len);

    // Consumes len bytes into out.
    bool Read(void* out, size_t len);

    // Consumes len bytes without copying them.
    bool Skip(size_t len);

    // False after any failed read or after SetFail().
    bool Good() const;
    void SetFail();

    // Drops all content and clears the failure mark.
    void Clear();

    // Number of bytes not yet consumed.
    size_t Size() const;
    bool Empty() const;

    // Pointer to the first unconsumed byte; valid until the next write.
    const unsigned char* Data() const;

    // Discards consumed bytes from the front of the buffer.
    void Compact();

    // Copies of the unconsumed bytes.
    ByteVec ToVector() const;
    std::string ToString() const;

private:
    ByteVec m_buf;
    size_t m_readPos;
    bool m_fail;
};

// consolidate datadir path build
// harden hd key derivation
// simplify shutdown sequence on shutdown
// drop hd key derivation
// harden headers sync window in the p2p layer
#endif
