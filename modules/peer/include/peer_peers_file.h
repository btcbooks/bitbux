#ifndef BITBUX_PEER_PEERS_FILE_H
#define BITBUX_PEER_PEERS_FILE_H

#include <string>
#include <vector>

#include "core_types.h"
#include "peer_addr_info.h"
#include "peer_addr_man.h"

// The address table is saved as: 4 magic bytes of the network, 4-byte
// format version, 4-byte entry count, the entries, and 4 checksum bytes
// (first bytes of the double SHA-256 of everything before them).

static const uint32 PEERS_FILE_VERSION = 1;
static const size_t PEERS_FILE_MAGIC_SIZE = 4;
static const size_t PEERS_FILE_CHECKSUM_SIZE = 4;

// Magic, version and count.
static const size_t PEERS_FILE_HEADER_SIZE = 12;

// Smallest and largest well-formed file.
static const size_t PEERS_FILE_MIN_SIZE = PEERS_FILE_HEADER_SIZE + PEERS_FILE_CHECKSUM_SIZE;
static const size_t PEERS_FILE_MAX_SIZE =
    PEERS_FILE_MIN_SIZE + ADDRMAN_MAX_ENTRIES * ADDR_INFO_SERIALIZED_SIZE;

// Builds the file image for a list of entries. Entries beyond
// ADDRMAN_MAX_ENTRIES are left out.
void EncodePeers(const std::vector<CAddrInfo>& entries, ByteVec& out);

// Parses a file image. Checks the size, the magic of the selected network,
// the format version, the checksum, the count and that the entries fill
// the file exactly. On failure *reason (when not null) says what is wrong.
bool DecodePeers(const ByteVec& data, std::vector<CAddrInfo>& entries, std::string* reason);

// Saves the table; the file is replaced atomically.
bool SavePeersFile(const std::string& path, const CAddrMan& table);

// Loads a saved table into the given one. A missing file is not an error.
// A damaged file is journaled, ignored and reported as false.
bool LoadPeersFile(const std::string& path, CAddrMan& table);

// clean up script interpreter stack on shutdown
#endif
