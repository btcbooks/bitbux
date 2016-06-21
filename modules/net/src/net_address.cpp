#include "net_address.h"

#include <string.h>
#include <netdb.h>
#include <sys/socket.h>
#include <netinet/in.h>

#include "core_serialize.h"
#include "util_log.h"
#include "util_sync.h"

namespace {

const unsigned int OCTET_MAX = 255;
const size_t OCTET_MAX_DIGITS = 3;
const unsigned int PORT_MAX = 65535;
const size_t PORT_MAX_DIGITS = 5;
const unsigned int DECIMAL_BASE = 10;
const size_t PORT_WIRE_SIZE = 2;
const unsigned int BITS_PER_BYTE = 8;
const unsigned int BYTE_MASK = 0xff;

// First-octet and second-octet values of the address classes.
const unsigned char NET_LOOPBACK = 127;
const unsigned char NET_THIS = 0;
const unsigned char NET_PRIVATE_A = 10;
const unsigned char NET_PRIVATE_B = 172;
const unsigned char NET_PRIVATE_B_LOW = 16;
const unsigned char NET_PRIVATE_B_HIGH = 31;
const unsigned char NET_PRIVATE_C = 192;
const unsigned char NET_PRIVATE_C_SECOND = 168;
const unsigned char NET_LINK_LOCAL = 169;
const unsigned char NET_LINK_LOCAL_SECOND = 254;
const unsigned char NET_MULTICAST_FIRST = 224;

// gethostbyname returns a pointer to static storage.
CCriticalSection g_resolveLock;

// Parses a non-empty run of decimal digits without sign, spaces or
// leading zeros, bounded in length and value.
bool ParseDecimal(const std::string& text, size_t maxDigits, unsigned int maxValue,
                  unsigned int* out) {
    if (text.empty() || text.size() > maxDigits) {
        return false;
    }
    if (text.size() > 1 && text[0] == '0') {
        return false;
    }
    unsigned int value = 0;
    for (size_t i = 0; i < text.size(); i++) {
        char c = text[i];
        if (c < '0' || c > '9') {
            return false;
        }
        value = value * DECIMAL_BASE + (unsigned int)(c - '0');
    }
    if (value > maxValue) {
        return false;
    }
    *out = value;
    return true;
}

// Parses exactly four dot-separated octets.
bool ParseDottedQuad(const std::string& text, unsigned char* ip) {
    size_t start = 0;
    for (size_t i = 0; i < NET_IPV4_SIZE; i++) {
        size_t end;
        if (i + 1 < NET_IPV4_SIZE) {
            end = text.find('.', start);
            if (end == std::string::npos) {
                return false;
            }
        } else {
            end = text.size();
        }
        unsigned int octet = 0;
        if (!ParseDecimal(text.substr(start, end - start), OCTET_MAX_DIGITS, OCTET_MAX, &octet)) {
            return false;
        }
        ip[i] = (unsigned char)octet;
        start = end + 1;
    }
    return true;
}

// Splits "host" or "host:port". A colon must be followed by a valid port.
bool SplitHostPort(const std::string& text, uint16 defaultPort, std::string& host,
                   uint16* port) {
    size_t colon = text.rfind(':');
    if (colon == std::string::npos) {
        host = text;
        *port = defaultPort;
        return !host.empty();
    }
    unsigned int value = 0;
    if (!ParseDecimal(text.substr(colon + 1), PORT_MAX_DIGITS, PORT_MAX, &value)) {
        return false;
    }
    host = text.substr(0, colon);
    *port = (uint16)value;
    return !host.empty();
}

}

CService::CService() {
    SetNull();
}

CService::CService(const unsigned char* ip4, uint16 port) {
    if (ip4 != NULL) {
        memcpy(m_ip, ip4, NET_IPV4_SIZE);
    } else {
        memset(m_ip, 0, NET_IPV4_SIZE);
    }
    m_port = port;
}

void CService::SetNull() {
    memset(m_ip, 0, NET_IPV4_SIZE);
    m_port = 0;
}

bool CService::IsNull() const {
    for (size_t i = 0; i < NET_IPV4_SIZE; i++) {
        if (m_ip[i] != 0) {
            return false;
        }
    }
    return m_port == 0;
}

bool CService::SetString(const std::string& text, uint16 defaultPort) {
    std::string host;
    uint16 port = 0;
    if (!SplitHostPort(text, defaultPort, host, &port)) {
        return false;
    }
    unsigned char ip[NET_IPV4_SIZE];
    if (!ParseDottedQuad(host, ip)) {
        return false;
    }
    memcpy(m_ip, ip, NET_IPV4_SIZE);
    m_port = port;
    return true;
}

std::string CService::ToString() const {
    return StrFormat("%u.%u.%u.%u:%u", (unsigned int)m_ip[0], (unsigned int)m_ip[1],
                     (unsigned int)m_ip[2], (unsigned int)m_ip[3], (unsigned int)m_port);
}

std::string CService::ToStringIp() const {
    return StrFormat("%u.%u.%u.%u", (unsigned int)m_ip[0], (unsigned int)m_ip[1],
                     (unsigned int)m_ip[2], (unsigned int)m_ip[3]);
}

bool CService::IsLoopback() const {
    return m_ip[0] == NET_LOOPBACK;
}

bool CService::IsPrivate() const {
    if (m_ip[0] == NET_PRIVATE_A) {
        return true;
    }
    if (m_ip[0] == NET_PRIVATE_B && m_ip[1] >= NET_PRIVATE_B_LOW && m_ip[1] <= NET_PRIVATE_B_HIGH) {
        return true;
    }
    if (m_ip[0] == NET_PRIVATE_C && m_ip[1] == NET_PRIVATE_C_SECOND) {
        return true;
    }
    if (m_ip[0] == NET_LINK_LOCAL && m_ip[1] == NET_LINK_LOCAL_SECOND) {
        return true;
    }
    return false;
}

bool CService::IsRoutable() const {
    if (IsNull() || IsLoopback() || IsPrivate()) {
        return false;
    }
    // 0.x.x.x is "this network"; 224 and above are multicast and reserved.
    if (m_ip[0] == NET_THIS || m_ip[0] >= NET_MULTICAST_FIRST) {
        return false;
    }
    return true;
}

uint32 CService::GetIpNumber() const {
    uint32 n = 0;
    for (size_t i = 0; i < NET_IPV4_SIZE; i++) {
        n = (n << BITS_PER_BYTE) | (uint32)m_ip[i];
    }
    return n;
}

uint32 CService::GetGroup() const {
    return ((uint32)m_ip[0] << BITS_PER_BYTE) | (uint32)m_ip[1];
}

bool operator==(const CService& a, const CService& b) {
    return memcmp(a.m_ip, b.m_ip, NET_IPV4_SIZE) == 0 && a.m_port == b.m_port;
}

bool operator!=(const CService& a, const CService& b) {
    return !(a == b);
}

bool operator<(const CService& a, const CService& b) {
    int c = memcmp(a.m_ip, b.m_ip, NET_IPV4_SIZE);
    if (c != 0) {
        return c < 0;
    }
    return a.m_port < b.m_port;
}

CDataStream& operator<<(CDataStream& s, const CService& v) {
    unsigned char port[PORT_WIRE_SIZE];
    port[0] = (unsigned char)((v.m_port >> BITS_PER_BYTE) & BYTE_MASK);
    port[1] = (unsigned char)(v.m_port & BYTE_MASK);
    s.Write(v.m_ip, NET_IPV4_SIZE);
    s.Write(port, PORT_WIRE_SIZE);
    return s;
}

CDataStream& operator>>(CDataStream& s, CService& v) {
    unsigned char port[PORT_WIRE_SIZE];
    s.Read(v.m_ip, NET_IPV4_SIZE);
    s.Read(port, PORT_WIRE_SIZE);
    if (!s.Good()) {
        v.SetNull();
        return s;
    }
    v.m_port = (uint16)(((unsigned int)port[0] << BITS_PER_BYTE) | (unsigned int)port[1]);
    return s;
}

CAddress::CAddress() : m_service(), m_services(0), m_time(0) {
}

CAddress::CAddress(const CService& service, uint64 services, uint32 time)
    : m_service(service), m_services(services), m_time(time) {
}

CDataStream& operator<<(CDataStream& s, const CAddress& v) {
    s << v.m_time;
    s << v.m_services;
    s << v.m_service;
    return s;
}

CDataStream& operator>>(CDataStream& s, CAddress& v) {
    s >> v.m_time;
    s >> v.m_services;
    s >> v.m_service;
    return s;
}

bool LookupHost(const std::string& hostPort, uint16 defaultPort, CService& out) {
    std::string host;
    uint16 port = 0;
    if (!SplitHostPort(hostPort, defaultPort, host, &port)) {
        return LogError("net: malformed host specification '%s'", hostPort.c_str());
    }

    // A literal address needs no resolver.
    unsigned char ip[NET_IPV4_SIZE];
    if (ParseDottedQuad(host, ip)) {
        out = CService(ip, port);
        return true;
    }

    bool found = false;
    {
        CScopedLock lock(g_resolveLock);
        struct hostent* entry = gethostbyname(host.c_str());
        if (entry != NULL && entry->h_addrtype == AF_INET &&
            entry->h_length == (int)NET_IPV4_SIZE && entry->h_addr_list != NULL &&
            entry->h_addr_list[0] != NULL) {
            // Copy out of the resolver's static storage before unlocking.
            memcpy(ip, entry->h_addr_list[0], NET_IPV4_SIZE);
            found = true;
        }
    }
    if (!found) {
        return LogError("net: cannot resolve host '%s'", host.c_str());
    }
    out = CService(ip, port);
    return true;
}
// clarify Base58Check round trip during reindex
// tighten checkqueue batching
// harden script cache
// trim fee estimation sample under load
