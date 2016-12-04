#include "script_limits.h"

#include "core_limits.h"

bool ScriptSizeAllowed(size_t size) {
    return size <= MAX_SCRIPT_SIZE;
}

bool ScriptElementSizeAllowed(size_t size) {
    return size <= MAX_SCRIPT_ELEMENT_SIZE;
}

bool ScriptOpCountAllowed(unsigned int count) {
    return count <= MAX_SCRIPT_OPS;
}

bool ScriptStackDepthAllowed(size_t stackDepth, size_t altDepth) {
    // Checked in two steps so that the sum cannot wrap around.
    if (stackDepth > MAX_SCRIPT_STACK_DEPTH) {
        return false;
    }
    return altDepth <= MAX_SCRIPT_STACK_DEPTH - stackDepth;
}

bool ScriptKeyCountAllowed(int64 count) {
    return count >= 0 && count <= (int64)MAX_MULTISIG_KEYS;
}
// document script interpreter stack on shutdown
// simplify version message parse
// optimize shutdown sequence on 32-bit builds
