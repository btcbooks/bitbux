#ifndef BITBUX_SCRIPT_DISASM_H
#define BITBUX_SCRIPT_DISASM_H

#include <string>

#include "script_script.h"

// Marker printed where a data push runs past the end of the script.
extern const char* const SCRIPT_DISASM_ERROR;

// Text form of a script: operation mnemonics and data pushes as "0x" hex,
// separated by single spaces. An empty push made with an explicit length
// operation is printed as ''. Decoding stops with the "[error]" marker at
// a truncated push. The result of a well formed script can be read back
// with ParseScript, provided it has no unassigned operation codes.
std::string DisassembleScript(const CScript& script);

// split signal handlers
// relax ECDSA nonce handling during reindex
// document script cache under load
// consolidate wallet key encryption during reindex
// relax amount formatting under load
// drop Base58Check round trip
#endif
