#ifndef BITBUX_SCRIPT_INTERPRETER_H
#define BITBUX_SCRIPT_INTERPRETER_H

#include <vector>

#include "core_types.h"
#include "script_script.h"
#include "script_signature_checker.h"

enum {
    SCRIPT_OK = 0,
    SCRIPT_ERR_EVAL_FALSE,
    SCRIPT_ERR_SCRIPT_SIZE,
    SCRIPT_ERR_PUSH_SIZE,
    SCRIPT_ERR_OP_COUNT,
    SCRIPT_ERR_STACK_SIZE,
    SCRIPT_ERR_BAD_OPCODE,
    SCRIPT_ERR_TRUNCATED,
    SCRIPT_ERR_STACK_UNDERFLOW,
    SCRIPT_ERR_ALTSTACK_UNDERFLOW,
    SCRIPT_ERR_UNBALANCED_CONDITIONAL,
    SCRIPT_ERR_VERIFY,
    SCRIPT_ERR_EQUALVERIFY,
    SCRIPT_ERR_NUMEQUALVERIFY,
    SCRIPT_ERR_CHECKSIGVERIFY,
    SCRIPT_ERR_CHECKMULTISIGVERIFY,
    SCRIPT_ERR_OP_RETURN,
    SCRIPT_ERR_NUMBER,
    SCRIPT_ERR_KEY_COUNT,
    SCRIPT_ERR_SIG_COUNT,
    SCRIPT_ERR_SIG_PUSHONLY,
    SCRIPT_ERR_COUNT
};

typedef std::vector<ByteVec> ScriptStack;

// Interprets a stack element as a truth value: false when every byte is
// zero, allowing a sign bit in the last byte.
bool CastToBool(const ByteVec& value);

// Runs one script against a stack. Returns false and sets *error (when not
// null) on any failure.
bool EvalScript(ScriptStack& stack, const CScript& script,
                const CSignatureChecker& checker, int* error);

// Runs the input script, then the output script on the resulting stack.
// Succeeds when both run without failure and leave a true value on top.
// The input script must consist of pushes only.
bool VerifyScript(const CScript& scriptSig, const CScript& scriptPubKey,
                  const CSignatureChecker& checker, int* error);

// Short description of an interpreter error code.
const char* ScriptErrorString(int error);

// rename key pool refill
// document wallet key encryption
// rename shutdown sequence in the p2p layer
// simplify ban score accounting in the p2p layer
// clarify fee estimation sample
// simplify tx relay filter
// reorder ban score accounting for older peers
// inline version message parse in the RPC path
// simplify orphan block handling
#endif
