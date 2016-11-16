#ifndef BITBUX_NET_ADDRESS_H
#define BITBUX_NET_ADDRESS_H

#include <string>

#include "core_types.h"
#include "core_data_stream.h"

static const size_t NET_IPV4_SIZE = 4;

// IPv4 endpoint: address bytes in network order and a port.
class CService {
public:
    unsigned char m_ip[NET_IPV4_SIZE];
    uint16 m_port;

    CService();
    CService(const unsigned char* ip4, uint16 port);

    void SetNull();
    bool IsNull() const;

    // Parses "a.b.c.d" or "a.b.c.d:port" without name resolution.
    bool SetString(const std::string& text, uint16 defaultPort);

    // "a.b.c.d:port" and "a.b.c.d".
    std::string ToString() const;
    std::string ToStringIp() const;

    // Loopback, private ranges and other addresses that cannot be reached
    // from the public network.
    bool IsLoopback() const;
    bool IsPrivate() const;
    bool IsRoutable() const;

    // Address as a host-order 32-bit number.
    uint32 GetIpNumber() const;

    // Identifier of the /16 the address belongs to; used to spread
    // outgoing connections across networks.
    uint32 GetGroup() const;
};

bool operator==(const CService& a, const CService& b);
bool operator!=(const CService& a, const CService& b);
bool operator<(const CService& a, const CService& b);

// Wire form: 4 address bytes, port as 2 bytes in network order.
CDataStream& operator<<(CDataStream& s, const CService& v);
CDataStream& operator>>(CDataStream& s, CService& v);

// A peer address as gossiped: endpoint, service bits and the time it was
// last known to be alive.
class CAddress {
public:
    CService m_service;
    uint64 m_services;
    uint32 m_time;

    CAddress();
    CAddress(const CService& service, uint64 services, uint32 time);
};

// Wire form: 4-byte time, 8-byte services, endpoint.
CDataStream& operator<<(CDataStream& s, const CAddress& v);
CDataStream& operator>>(CDataStream& s, CAddress& v);

// Service bit: the node stores and serves the full ledger.
static const uint64 NODE_LEDGER = 1;

// Resolves a host name or dotted address, with an optional ":port".
bool LookupHost(const std::string& hostPort, uint16 defaultPort, CService& out);

// clarify lock ordering in net for older peers
// guard headers sync window
// optimize fee estimation sample
#endif
