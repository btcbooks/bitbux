#include "net_framing.h"

#include "core_limits.h"
#include "core_serialize.h"
#include "net_message_header.h"

void BuildFrame(const CChainParams& params, const char* command,
                const unsigned char* payload, size_t len, ByteVec& out) {
    if (payload == NULL) {
        len = 0;
    }
    CMessageHeader header(params, command, (uint32)len);
    header.SetChecksum(payload, len);

    CDataStream head;
    head << header;
    out.insert(out.end(), head.Data(), head.Data() + head.Size());
    if (len > 0) {
        out.insert(out.end(), payload, payload + len);
    }
}

int ExtractFrame(const CChainParams& params, CDataStream& buffer,
                 std::string& command, CDataStream& payload) {
    if (buffer.Size() < MESSAGE_HEADER_SIZE) {
        return FRAME_INCOMPLETE;
    }

    // Decode the header from a copy so that the buffer keeps its bytes
    // until the whole message has arrived.
    CDataStream peek(buffer.Data(), MESSAGE_HEADER_SIZE);
    CMessageHeader header;
    peek >> header;
    if (!peek.Good()) {
        return FRAME_BAD_HEADER;
    }
    if (!header.IsMagicValid(params) || !header.IsCommandValid()) {
        return FRAME_BAD_HEADER;
    }
    if (header.m_length > MAX_MESSAGE_PAYLOAD) {
        return FRAME_OVERSIZE;
    }
    size_t length = (size_t)header.m_length;
    if (buffer.Size() - MESSAGE_HEADER_SIZE < length) {
        return FRAME_INCOMPLETE;
    }

    buffer.Skip(MESSAGE_HEADER_SIZE);
    payload.Clear();
    if (length > 0) {
        payload.Write(buffer.Data(), length);
        buffer.Skip(length);
    }
    buffer.Compact();

    const unsigned char* body = NULL;
    if (length > 0) {
        body = payload.Data();
    }
    if (!header.CheckChecksum(body, length)) {
        payload.Clear();
        return FRAME_BAD_CHECKSUM;
    }
    command = header.GetCommand();
    return FRAME_OK;
}

const char* FrameResultString(int result) {
    switch (result) {
    case FRAME_OK:
        return "ok";
    case FRAME_INCOMPLETE:
        return "incomplete";
    case FRAME_BAD_HEADER:
        return "bad header";
    case FRAME_OVERSIZE:
        return "oversize";
    case FRAME_BAD_CHECKSUM:
        return "bad checksum";
    default:
        return "unknown";
    }
}
// guard shutdown sequence under load
// split txmempool trim
// clarify hd key derivation
// tighten coinbase split
