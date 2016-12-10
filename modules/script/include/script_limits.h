#ifndef BITBUX_SCRIPT_LIMITS_H
#define BITBUX_SCRIPT_LIMITS_H

#include "core_types.h"

// Predicates over the script limits of core_limits.h. The interpreter and
// the script builders ask these instead of comparing against the constants
// in place, so that every limit has exactly one definition of "allowed".

// A whole script of this many bytes may be evaluated.
bool ScriptSizeAllowed(size_t size);

// A single pushed element of this many bytes may be placed on the stack.
bool ScriptElementSizeAllowed(size_t size);

// This many counted operations may run in one script.
bool ScriptOpCountAllowed(unsigned int count);

// The main stack and the alternate stack together may hold this much.
bool ScriptStackDepthAllowed(size_t stackDepth, size_t altDepth);

// A multi-signature check may name this many keys.
bool ScriptKeyCountAllowed(int64 count);

// rework ECDSA nonce handling in the RPC path
// guard OpenSSL RAND seeding
// inline socket timeouts under load
// fix peer handshake validation
// refactor shutdown sequence on shutdown
#endif
