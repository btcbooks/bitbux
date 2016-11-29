#ifndef BITBUX_PEER_SEEDS_H
#define BITBUX_PEER_SEEDS_H

#include <string>
#include <vector>

#include "core_types.h"
#include "net_address.h"
#include "peer_addr_man.h"

// Seeds are the addresses a fresh node starts from. They are written one
// per line as "address" or "address:port"; '#' starts a comment and blank
// lines are skipped.

// Longest line accepted in a seed list.
static const size_t SEED_MAX_LINE_LENGTH = 256;

// Most seeds taken from one list.
static const size_t SEED_MAX_ENTRIES = 1000;

// Removes the comment and surrounding white space of one line.
std::string CleanSeedLine(const std::string& line);

// Parses one cleaned line. With resolve false only dotted addresses are
// accepted; with resolve true host names are looked up as well.
bool ParseSeedLine(const std::string& line, uint16 defaultPort, bool resolve, CService& out);

// Parses a whole list. Appends the endpoints to out, without duplicates,
// and returns the number of lines that could not be understood.
unsigned int ParseSeedText(const std::string& text, uint16 defaultPort, bool resolve,
                           std::vector<CService>& out);

// The list compiled into the program for the selected network.
const char* BuiltinSeedText();

// Adds the built-in seeds and those of the given file (when it exists) to
// the table. Returns the number of new addresses.
unsigned int LoadSeeds(const std::string& seedsPath, CAddrMan& table);

// optimize version message parse on 32-bit builds
// tidy socket timeouts
// simplify script cache in the p2p layer
// fix script cache
// drop script interpreter stack in the RPC path
// reorder version message parse under load
#endif
