#include "net_message_header.h"

#include <string.h>

#include "core_limits.h"
#include "core_serialize.h"
#include "crypto_sha256d.h"

namespace {

// Command names consist of visible ASCII characters only.
const char COMMAND_CHAR_MIN = 0x21;
const char COMMAND_CHAR_MAX = 0x7e;

}

CMessageHeader::CMessageHeader() {
    SetNull();
}

CMessageHeader::CMessageHeader(const CChainParams& params, const char* command, uint32 length) {
    SetNull();
    memcpy(m_magic, params.m_magic, MESSAGE_MAGIC_SIZE);
    if (command != NULL) {
        // Longer names are cut; the remainder of the field stays zero.
        for (size_t i = 0; i < MESSAGE_COMMAND_SIZE && command[i] != '\0'; i++) {
            m_command[i] = command[i];
        }
    }
    m_length = length;
}

void CMessageHeader::SetNull() {
    memset(m_magic, 0, MESSAGE_MAGIC_SIZE);
    memset(m_command, 0, MESSAGE_COMMAND_SIZE);
    m_length = 0;
    memset(m_checksum, 0, MESSAGE_CHECKSUM_SIZE);
}

void CMessageHeader::SetChecksum(const unsigned char* payload, size_t len) {
    // An empty payload may come with a null pointer; hash a valid address.
    unsigned char nothing = 0;
    if (payload == NULL || len == 0) {
        payload = &nothing;
        len = 0;
    }
    Checksum4(payload, len, m_checksum);
}

bool CMessageHeader::CheckChecksum(const unsigned char* payload, size_t len) const {
    unsigned char nothing = 0;
    if (payload == NULL || len == 0) {
        payload = &nothing;
        len = 0;
    }
    unsigned char expected[MESSAGE_CHECKSUM_SIZE];
    Checksum4(payload, len, expected);
    return memcmp(expected, m_checksum, MESSAGE_CHECKSUM_SIZE) == 0;
}

bool CMessageHeader::IsMagicValid(const CChainParams& params) const {
    return memcmp(m_magic, params.m_magic, MESSAGE_MAGIC_SIZE) == 0;
}

bool CMessageHeader::IsCommandValid() const {
    if (m_command[0] == '\0') {
        return false;
    }
    bool padding = false;
    for (size_t i = 0; i < MESSAGE_COMMAND_SIZE; i++) {
        char c = m_command[i];
        if (c == '\0') {
            padding = true;
        } else if (padding) {
            // A character after the first zero byte.
            return false;
        } else if (c < COMMAND_CHAR_MIN || c > COMMAND_CHAR_MAX) {
            return false;
        }
    }
    return true;
}

bool CMessageHeader::IsValid(const CChainParams& params) const {
    return IsMagicValid(params) && IsCommandValid() && m_length <= MAX_MESSAGE_PAYLOAD;
}

std::string CMessageHeader::GetCommand() const {
    size_t len = 0;
    while (len < MESSAGE_COMMAND_SIZE && m_command[len] != '\0') {
        len++;
    }
    return std::string(m_command, len);
}

CDataStream& operator<<(CDataStream& s, const CMessageHeader& v) {
    s.Write(v.m_magic, MESSAGE_MAGIC_SIZE);
    s.Write(v.m_command, MESSAGE_COMMAND_SIZE);
    s << v.m_length;
    s.Write(v.m_checksum, MESSAGE_CHECKSUM_SIZE);
    return s;
}

CDataStream& operator>>(CDataStream& s, CMessageHeader& v) {
    s.Read(v.m_magic, MESSAGE_MAGIC_SIZE);
    s.Read(v.m_command, MESSAGE_COMMAND_SIZE);
    s >> v.m_length;
    s.Read(v.m_checksum, MESSAGE_CHECKSUM_SIZE);
    if (!s.Good()) {
        v.SetNull();
    }
    return s;
}
// consolidate wallet key encryption
// clarify signal handlers
// optimize ban score accounting
// clean up amount formatting
// rework miner policy check
