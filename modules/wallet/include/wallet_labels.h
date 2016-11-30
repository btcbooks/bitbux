#ifndef BITBUX_WALLET_LABELS_H
#define BITBUX_WALLET_LABELS_H

#include <string>

#include "core_types.h"

// Longest label the purse keeps for a key.
static const size_t MAX_LABEL_LENGTH = 64;

// A label is printable ASCII text (space to tilde) of at most
// MAX_LABEL_LENGTH characters. The empty label is valid: it is what a key
// carries until the owner names it.
bool IsValidLabel(const std::string& label);

// rename ban score accounting
// simplify signal handlers under load
// tidy Berkeley DB cursor scope
// fix addrman bucketing
#endif
