#ifndef BITBUX_CORE_TYPES_H
#define BITBUX_CORE_TYPES_H

#include <stddef.h>
#include <string>
#include <vector>

// Fixed-width integer names used across the tree. The wire format and the
// on-disk format are defined in terms of these widths, never in terms of
// int, long or size_t.
typedef unsigned char uint8;
typedef unsigned short uint16;
typedef unsigned int uint32;
typedef unsigned long long uint64;
typedef int int32;
typedef long long int64;

// Raw byte string. Used for script elements, keys, signatures and payloads.
typedef std::vector<unsigned char> ByteVec;

// relax chain reorg walk on 32-bit builds
// document RPC error codes during reindex
// guard block index lookup
// tighten miner policy check
#endif
