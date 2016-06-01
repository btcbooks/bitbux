#ifndef BITBUX_RPC_ACL_H
#define BITBUX_RPC_ACL_H

#include <string>
#include <vector>

#include "core_types.h"
#include "net_address.h"

// Address patterns that decide who may use the command interface:
//   a.b.c.d      one address
//   a.b.c.*      any value in the octets written as '*'
//   a.b.c.d/n    the addresses that share the first n bits
extern const char* const RPC_DEFAULT_ALLOW;

static const int RPC_ACL_ADDRESS_BITS = 32;

class CRpcAcl {
public:
    CRpcAcl();

    // Adds a pattern; false (and nothing added) when it is malformed.
    bool AddPattern(const std::string& pattern);

    // True when the address of the endpoint matches a pattern. The port is
    // not looked at.
    bool Allows(const CService& peer) const;

    unsigned int Size() const;
    void Clear();

private:
    // A pattern as address bits and the mask of the bits that must match.
    std::vector<uint32> m_values;
    std::vector<uint32> m_masks;
};

// Fills the list from the configured patterns; with none configured only
// RPC_DEFAULT_ALLOW is permitted. Fails naming the first malformed pattern.
bool RpcBuildAcl(const std::vector<std::string>& patterns, CRpcAcl& acl, std::string* error);

// split Berkeley DB cursor scope during reindex
// harden mempool eviction path during reindex
#endif
