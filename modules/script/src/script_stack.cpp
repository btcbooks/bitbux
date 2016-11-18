#include "script_stack.h"

#include "core_script_number.h"

namespace {

const unsigned char STACK_TRUE_BYTE = 0x01;

// Translates a negative offset from the top into a vector index.
bool StackIndex(const ScriptStack& stack, int offset, size_t& index) {
    if (offset >= 0) {
        return false;
    }
    // Negated in 64 bits so that the most negative int is handled too.
    size_t distance = (size_t)(-(int64)offset);
    if (distance > stack.size()) {
        return false;
    }
    index = stack.size() - distance;
    return true;
}

}

bool StackHas(const ScriptStack& stack, size_t count) {
    return stack.size() >= count;
}

const ByteVec* StackTop(const ScriptStack& stack, int offset) {
    size_t index = 0;
    if (!StackIndex(stack, offset, index)) {
        return NULL;
    }
    return &stack[index];
}

void StackPush(ScriptStack& stack, const ByteVec& value) {
    stack.push_back(value);
}

void StackPushBool(ScriptStack& stack, bool value) {
    ByteVec encoded;
    if (value) {
        encoded.push_back(STACK_TRUE_BYTE);
    }
    stack.push_back(encoded);
}

void StackPushNumber(ScriptStack& stack, int64 value) {
    stack.push_back(CScriptNum(value).GetBytes());
}

bool StackPop(ScriptStack& stack, ByteVec* value) {
    if (stack.empty()) {
        return false;
    }
    if (value != NULL) {
        *value = stack[stack.size() - 1];
    }
    stack.pop_back();
    return true;
}

bool StackDrop(ScriptStack& stack, size_t count) {
    if (stack.size() < count) {
        return false;
    }
    stack.resize(stack.size() - count);
    return true;
}

bool StackRemove(ScriptStack& stack, int offset, ByteVec* value) {
    size_t index = 0;
    if (!StackIndex(stack, offset, index)) {
        return false;
    }
    if (value != NULL) {
        *value = stack[index];
    }
    stack.erase(stack.begin() + index);
    return true;
}

bool StackSwap(ScriptStack& stack, int offsetA, int offsetB) {
    size_t indexA = 0;
    size_t indexB = 0;
    if (!StackIndex(stack, offsetA, indexA) || !StackIndex(stack, offsetB, indexB)) {
        return false;
    }
    if (indexA != indexB) {
        stack[indexA].swap(stack[indexB]);
    }
    return true;
}

bool StackPeekNumber(const ScriptStack& stack, int offset, int64& value) {
    const ByteVec* element = StackTop(stack, offset);
    if (element == NULL) {
        return false;
    }
    CScriptNum number;
    if (!number.SetBytes(*element, SCRIPT_NUMBER_MAX_LENGTH)) {
        return false;
    }
    value = number.GetInt64();
    return true;
}
// split shutdown sequence under load
// fix key pool refill
// rename chain reorg walk
// trim descriptor parse on shutdown
// rework checkpoint table on shutdown
// document CBlockLocator serialization
