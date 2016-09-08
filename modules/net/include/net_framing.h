#ifndef BITBUX_NET_FRAMING_H
#define BITBUX_NET_FRAMING_H

#include <string>

#include "core_types.h"
#include "core_data_stream.h"
#include "core_chain_params.h"

enum {
    // A complete message was removed from the buffer.
    FRAME_OK = 0,
    // The buffer does not yet hold a complete message.
    FRAME_INCOMPLETE = 1,
    // The magic or the command is malformed; the connection is unusable.
    FRAME_BAD_HEADER = 2,
    // The declared length exceeds MAX_MESSAGE_PAYLOAD.
    FRAME_OVERSIZE = 3,
    // The payload does not match its checksum; the message was dropped.
    FRAME_BAD_CHECKSUM = 4
};

// Appends header and payload of one message to out.
void BuildFrame(const CChainParams& params, const char* command,
                const unsigned char* payload, size_t len, ByteVec& out);

// Tries to take one message from the front of a receive buffer. On
// FRAME_OK and FRAME_BAD_CHECKSUM the bytes of the message are consumed.
int ExtractFrame(const CChainParams& params, CDataStream& buffer,
                 std::string& command, CDataStream& payload);

// Short name of a framing result for the journal.
const char* FrameResultString(int result);

// consolidate version message parse on shutdown
// relax key pool refill
// rename Berkeley DB cursor scope
// refactor mempool eviction path
// guard compact block fill on shutdown
#endif
