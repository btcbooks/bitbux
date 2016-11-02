#include "rpc_acl.h"

namespace {

const size_t OCTET_COUNT = 4;
const size_t OCTET_MAX_DIGITS = 3;
const size_t PREFIX_MAX_DIGITS = 2;
const unsigned int OCTET_MAX_VALUE = 255;
const unsigned int OCTET_BITS = 8;
const uint32 OCTET_MASK = 0xff;
const uint32 FULL_MASK = 0xffffffff;
const unsigned int DECIMAL_BASE = 10;

std::string Trim(const std::string& text)
{
    size_t first = 0;
    size_t last = text.size();
    while (first < last && (text[first] == ' ' || text[first] == '\t')) {
        ++first;
    }
    while (last > first && (text[last - 1] == ' ' || text[last - 1] == '\t')) {
        --last;
    }
    return text.substr(first, last - first);
}

// Plain decimal number without sign or leading zeros.
bool ParseSmallNumber(const std::string& text, size_t maxDigits, unsigned int* value)
{
    if (text.empty() || text.size() > maxDigits) {
        return false;
    }
    if (text.size() > 1 && text[0] == '0') {
        return false;
    }
    unsigned int result = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] < '0' || text[i] > '9') {
            return false;
        }
        result = result * DECIMAL_BASE + (unsigned int)(text[i] - '0');
    }
    *value = result;
    return true;
}

uint32 PrefixMask(unsigned int bits)
{
    if (bits == 0) {
        return 0;
    }
    return FULL_MASK << ((unsigned int)RPC_ACL_ADDRESS_BITS - bits);
}

uint32 AddressBits(const CService& peer)
{
    uint32 bits = 0;
    for (size_t i = 0; i < OCTET_COUNT; ++i) {
        bits = (bits << OCTET_BITS) | (uint32)peer.m_ip[i];
    }
    return bits;
}

}

const char* const RPC_DEFAULT_ALLOW = "127.0.0.1";

CRpcAcl::CRpcAcl() : m_values(), m_masks()
{
}

bool CRpcAcl::AddPattern(const std::string& pattern)
{
    std::string text = Trim(pattern);
    if (text.empty()) {
        return false;
    }

    bool hasPrefix = false;
    unsigned int prefixBits = (unsigned int)RPC_ACL_ADDRESS_BITS;
    size_t slash = text.find('/');
    if (slash != std::string::npos) {
        if (!ParseSmallNumber(text.substr(slash + 1), PREFIX_MAX_DIGITS, &prefixBits) ||
            prefixBits > (unsigned int)RPC_ACL_ADDRESS_BITS) {
            return false;
        }
        hasPrefix = true;
        text = text.substr(0, slash);
    }

    uint32 value = 0;
    uint32 mask = 0;
    size_t pos = 0;
    for (size_t octet = 0; octet < OCTET_COUNT; ++octet) {
        size_t dot = text.find('.', pos);
        bool last = octet + 1 == OCTET_COUNT;
        // Exactly three dots: the last octet runs to the end of the text.
        if (last != (dot == std::string::npos)) {
            return false;
        }
        std::string part = last ? text.substr(pos) : text.substr(pos, dot - pos);
        pos = last ? text.size() : dot + 1;

        value <<= OCTET_BITS;
        mask <<= OCTET_BITS;
        if (part == "*") {
            // A wildcard and a prefix length would contradict each other.
            if (hasPrefix) {
                return false;
            }
            continue;
        }
        unsigned int number = 0;
        if (!ParseSmallNumber(part, OCTET_MAX_DIGITS, &number) || number > OCTET_MAX_VALUE) {
            return false;
        }
        value |= (uint32)number;
        mask |= OCTET_MASK;
    }

    if (hasPrefix) {
        mask = PrefixMask(prefixBits);
    }
    m_values.push_back(value & mask);
    m_masks.push_back(mask);
    return true;
}

bool CRpcAcl::Allows(const CService& peer) const
{
    uint32 bits = AddressBits(peer);
    for (size_t i = 0; i < m_values.size(); ++i) {
        if ((bits & m_masks[i]) == m_values[i]) {
            return true;
        }
    }
    return false;
}

unsigned int CRpcAcl::Size() const
{
    return (unsigned int)m_values.size();
}

void CRpcAcl::Clear()
{
    m_values.clear();
    m_masks.clear();
}

bool RpcBuildAcl(const std::vector<std::string>& patterns, CRpcAcl& acl, std::string* error)
{
    acl.Clear();
    if (patterns.empty()) {
        return acl.AddPattern(RPC_DEFAULT_ALLOW);
    }
    for (size_t i = 0; i < patterns.size(); ++i) {
        if (!acl.AddPattern(patterns[i])) {
            if (error != NULL) {
                *error = "malformed rpcallowip pattern: " + patterns[i];
            }
            acl.Clear();
            return false;
        }
    }
    return true;
}
// relax lock ordering in net on 32-bit builds
// guard shutdown sequence
// document shutdown sequence in the p2p layer
