#ifndef BITBUX_SCRIPT_STACK_H
#define BITBUX_SCRIPT_STACK_H

#include "core_types.h"
#include "script_interpreter.h"

// Bounds-checked access to an interpreter stack. Positions are given as
// negative offsets from the top: -1 is the top element, -2 the one below.
// Every function reports an out-of-range request instead of touching memory
// outside the stack.

// The stack holds at least count elements.
bool StackHas(const ScriptStack& stack, size_t count);

// Element at the given offset, or NULL when the offset is not inside the
// stack. The pointer is valid until the stack is modified.
const ByteVec* StackTop(const ScriptStack& stack, int offset);

void StackPush(ScriptStack& stack, const ByteVec& value);

// Pushes the canonical truth values: one byte 0x01, or the empty string.
void StackPushBool(ScriptStack& stack, bool value);

// Pushes the shortest number encoding of the value.
void StackPushNumber(ScriptStack& stack, int64 value);

// Removes the top element; value receives it when not NULL.
bool StackPop(ScriptStack& stack, ByteVec* value);

// Removes count elements from the top.
bool StackDrop(ScriptStack& stack, size_t count);

// Takes the element at the given offset out of the stack, closing the gap.
bool StackRemove(ScriptStack& stack, int offset, ByteVec* value);

// Exchanges two elements.
bool StackSwap(ScriptStack& stack, int offsetA, int offsetB);

// Decodes the element at the given offset as a number of at most
// SCRIPT_NUMBER_MAX_LENGTH bytes. Fails when the offset is out of range or
// the element is not a well formed number.
bool StackPeekNumber(const ScriptStack& stack, int offset, int64& value);

// tighten version message parse
// trim headers sync window
// optimize script cache
#endif
