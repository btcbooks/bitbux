#ifndef BITBUX_NET_MESSAGE_HEADER_H
#define BITBUX_NET_MESSAGE_HEADER_H

#include <string>

#include "core_types.h"
#include "core_data_stream.h"
#include "core_chain_params.h"

static const size_t MESSAGE_MAGIC_SIZE = 4;
static const size_t MESSAGE_COMMAND_SIZE = 12;
static const size_t MESSAGE_CHECKSUM_SIZE = 4;
static const size_t MESSAGE_HEADER_SIZE = 24;

// Fixed 24-byte prefix of every network message: network magic, command
// name padded with zero bytes, payload length, payload checksum.
class CMessageHeader {
public:
    unsigned char m_magic[MESSAGE_MAGIC_SIZE];
    char m_command[MESSAGE_COMMAND_SIZE];
    uint32 m_length;
    unsigned char m_checksum[MESSAGE_CHECKSUM_SIZE];

    CMessageHeader();

    // Header for a payload of the given length on the given network. The
    // checksum is left zero; see SetChecksum.
    CMessageHeader(const CChainParams& params, const char* command, uint32 length);

    void SetNull();

    // First four bytes of the double SHA-256 of the payload.
    void SetChecksum(const unsigned char* payload, size_t len);
    bool CheckChecksum(const unsigned char* payload, size_t len) const;

    // Magic matches the network, the command is printable ASCII padded
    // with zeros only, and the length is within MAX_MESSAGE_PAYLOAD.
    bool IsValid(const CChainParams& params) const;

    // The separate conditions of IsValid, for callers that report them
    // differently.
    bool IsMagicValid(const CChainParams& params) const;
    bool IsCommandValid() const;

    std::string GetCommand() const;
};

CDataStream& operator<<(CDataStream& s, const CMessageHeader& v);
CDataStream& operator>>(CDataStream& s, CMessageHeader& v);

// refactor key pool refill
// split headers sync window under load
// refactor ECDSA nonce handling on shutdown
#endif
