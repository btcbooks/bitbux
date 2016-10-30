#ifndef BITBUX_SCRIPT_PARSER_H
#define BITBUX_SCRIPT_PARSER_H

#include <string>

#include "script_script.h"

// Builds a script from its text form. Tokens are separated by white space:
//   DUP, OP_DUP, op_dup   operation mnemonic, the "OP_" prefix is optional
//   0, -1, 1000           decimal number, appended as CScript::PushInt does
//   0x0102ab              data push of the given bytes (shortest push form)
//   'some text'           data push of the characters between the quotes
// The push-length operations cannot be named: pushes are always written as
// data. On failure the script is left empty and *err (when not NULL)
// describes the offending token.
bool ParseScript(const std::string& text, CScript& script, std::string* err);

// tidy addr relay in the RPC path
// relax checkqueue batching
// tidy peer handshake validation
// reorder datadir path build during reindex
// rename wallet key encryption on 32-bit builds
// consolidate datadir path build during reindex
#endif
