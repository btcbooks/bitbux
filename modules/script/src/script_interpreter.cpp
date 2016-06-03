#include "script_interpreter.h"

#include "core_limits.h"
#include "core_script_number.h"
#include "core_uint256.h"
#include "crypto_hash160.h"
#include "crypto_ripemd160.h"
#include "crypto_sha256.h"
#include "crypto_sha256d.h"
#include "script_limits.h"
#include "script_opcodes.h"
#include "script_stack.h"

namespace {

// Sign bit of a number encoding; a lone sign bit in the last byte is
// "negative zero" and counts as false.
const unsigned char NUMBER_SIGN_BIT = 0x80;

// Most operands any arithmetic operation takes (OP_WITHIN).
const size_t MAX_NUMERIC_OPERANDS = 3;

// Elements on the stack that a multi-signature check needs besides the
// keys and the signatures: the two counts.
const size_t MULTISIG_COUNT_ELEMENTS = 2;

// Everything one run of EvalScript carries from operation to operation.
struct CEvalState {
    ScriptStack* m_stack;
    ScriptStack m_alt;
    const CScript* m_script;
    const CSignatureChecker* m_checker;
    // Offset just past the last executed OP_CODESEPARATOR.
    size_t m_codeStart;
    // Operations counted toward MAX_SCRIPT_OPS so far.
    unsigned int m_opCount;
    // One entry per open OP_IF: whether its current branch is taken.
    std::vector<bool> m_cond;
};

const char* const SCRIPT_ERROR_TEXT[SCRIPT_ERR_COUNT] = {
    "no error",
    "script finished with a false value on the stack",
    "script is larger than allowed",
    "pushed element is larger than allowed",
    "too many operations",
    "stack grew beyond the allowed depth",
    "unassigned operation code",
    "data push runs past the end of the script",
    "operation needs more stack elements than present",
    "alternate stack is empty",
    "conditional is not balanced",
    "OP_VERIFY found a false value",
    "OP_EQUALVERIFY found different values",
    "OP_NUMEQUALVERIFY found different numbers",
    "OP_CHECKSIGVERIFY found a bad signature",
    "OP_CHECKMULTISIGVERIFY found bad signatures",
    "OP_RETURN was executed",
    "operand is not a well formed number",
    "key count of a multi-signature check is out of range",
    "signature count of a multi-signature check is out of range",
    "input script contains operations other than pushes"
};

const char* const SCRIPT_ERROR_UNKNOWN_TEXT = "unknown script error";

bool Fail(int* error, int code) {
    if (error != NULL) {
        *error = code;
    }
    return false;
}

// Pointer usable with a length even for an empty vector.
const unsigned char* DataPtr(const ByteVec& data) {
    static const unsigned char EMPTY_BYTE = 0;
    if (data.empty()) {
        return &EMPTY_BYTE;
    }
    return &data[0];
}

// True when every open conditional is on its taken branch.
bool IsExecuting(const std::vector<bool>& cond) {
    for (size_t i = 0; i < cond.size(); i++) {
        if (!cond[i]) {
            return false;
        }
    }
    return true;
}

// The part of the running script that signatures commit to.
CScript CurrentSubscript(const CEvalState& st) {
    const ByteVec& bytes = st.m_script->Bytes();
    return CScript(ByteVec(bytes.begin() + st.m_codeStart, bytes.end()));
}

// OP_IF, OP_NOTIF, OP_ELSE and OP_ENDIF. These run in skipped branches
// too, because the nesting has to be followed to find the matching end.
int ExecConditional(int opcode, CEvalState& st, bool executing) {
    ScriptStack& stack = *st.m_stack;
    if (opcode == OP_IF || opcode == OP_NOTIF) {
        bool taken = false;
        if (executing) {
            const ByteVec* top = StackTop(stack, -1);
            if (top == NULL) {
                return SCRIPT_ERR_STACK_UNDERFLOW;
            }
            taken = CastToBool(*top);
            if (opcode == OP_NOTIF) {
                taken = !taken;
            }
            StackPop(stack, NULL);
        }
        st.m_cond.push_back(taken);
        return SCRIPT_OK;
    }
    if (st.m_cond.empty()) {
        return SCRIPT_ERR_UNBALANCED_CONDITIONAL;
    }
    if (opcode == OP_ELSE) {
        size_t last = st.m_cond.size() - 1;
        st.m_cond[last] = !st.m_cond[last];
    } else {
        st.m_cond.pop_back();
    }
    return SCRIPT_OK;
}

int ExecStackOp(int opcode, CEvalState& st) {
    ScriptStack& stack = *st.m_stack;
    ByteVec a;
    ByteVec b;
    switch (opcode) {
    case OP_DUP:
        if (!StackHas(stack, 1)) {
            return SCRIPT_ERR_STACK_UNDERFLOW;
        }
        a = *StackTop(stack, -1);
        StackPush(stack, a);
        return SCRIPT_OK;
    case OP_DROP:
        if (!StackPop(stack, NULL)) {
            return SCRIPT_ERR_STACK_UNDERFLOW;
        }
        return SCRIPT_OK;
    case OP_SWAP:
        if (!StackSwap(stack, -1, -2)) {
            return SCRIPT_ERR_STACK_UNDERFLOW;
        }
        return SCRIPT_OK;
    case OP_OVER:
        if (!StackHas(stack, 2)) {
            return SCRIPT_ERR_STACK_UNDERFLOW;
        }
        a = *StackTop(stack, -2);
        StackPush(stack, a);
        return SCRIPT_OK;
    case OP_ROT:
        // x1 x2 x3 -> x2 x3 x1
        if (!StackRemove(stack, -3, &a)) {
            return SCRIPT_ERR_STACK_UNDERFLOW;
        }
        StackPush(stack, a);
        return SCRIPT_OK;
    case OP_PICK:
    case OP_ROLL: {
        int64 n = 0;
        if (!StackHas(stack, 1)) {
            return SCRIPT_ERR_STACK_UNDERFLOW;
        }
        if (!StackPeekNumber(stack, -1, n)) {
            return SCRIPT_ERR_NUMBER;
        }
        StackPop(stack, NULL);
        // n counts from the top of what is left: 0 is the top itself.
        if (n < 0 || (uint64)n >= (uint64)stack.size()) {
            return SCRIPT_ERR_STACK_UNDERFLOW;
        }
        int offset = -1 - (int)n;
        if (opcode == OP_PICK) {
            a = *StackTop(stack, offset);
        } else {
            StackRemove(stack, offset, &a);
        }
        StackPush(stack, a);
        return SCRIPT_OK;
    }
    case OP_DEPTH:
        StackPushNumber(stack, (int64)stack.size());
        return SCRIPT_OK;
    case OP_SIZE:
        if (!StackHas(stack, 1)) {
            return SCRIPT_ERR_STACK_UNDERFLOW;
        }
        StackPushNumber(stack, (int64)StackTop(stack, -1)->size());
        return SCRIPT_OK;
    case OP_NIP:
        // x1 x2 -> x2
        if (!StackRemove(stack, -2, NULL)) {
            return SCRIPT_ERR_STACK_UNDERFLOW;
        }
        return SCRIPT_OK;
    case OP_TUCK:
        // x1 x2 -> x2 x1 x2
        if (!StackHas(stack, 2)) {
            return SCRIPT_ERR_STACK_UNDERFLOW;
        }
        StackPop(stack, &b);
        StackPop(stack, &a);
        StackPush(stack, b);
        StackPush(stack, a);
        StackPush(stack, b);
        return SCRIPT_OK;
    case OP_2DUP:
        if (!StackHas(stack, 2)) {
            return SCRIPT_ERR_STACK_UNDERFLOW;
        }
        a = *StackTop(stack, -2);
        b = *StackTop(stack, -1);
        StackPush(stack, a);
        StackPush(stack, b);
        return SCRIPT_OK;
    case OP_2DROP:
        if (!StackDrop(stack, 2)) {
            return SCRIPT_ERR_STACK_UNDERFLOW;
        }
        return SCRIPT_OK;
    case OP_TOALT:
        if (!StackPop(stack, &a)) {
            return SCRIPT_ERR_STACK_UNDERFLOW;
        }
        StackPush(st.m_alt, a);
        return SCRIPT_OK;
    case OP_FROMALT:
        if (!StackPop(st.m_alt, &a)) {
            return SCRIPT_ERR_ALTSTACK_UNDERFLOW;
        }
        StackPush(stack, a);
        return SCRIPT_OK;
    case OP_IFDUP:
        if (!StackHas(stack, 1)) {
            return SCRIPT_ERR_STACK_UNDERFLOW;
        }
        a = *StackTop(stack, -1);
        if (CastToBool(a)) {
            StackPush(stack, a);
        }
        return SCRIPT_OK;
    default:
        return SCRIPT_ERR_BAD_OPCODE;
    }
}

int ExecEqualityOp(int opcode, CEvalState& st) {
    ScriptStack& stack = *st.m_stack;
    if (!StackHas(stack, 2)) {
        return SCRIPT_ERR_STACK_UNDERFLOW;
    }
    bool equal = (*StackTop(stack, -1) == *StackTop(stack, -2));
    StackDrop(stack, 2);
    if (opcode == OP_EQUALVERIFY) {
        return equal ? SCRIPT_OK : SCRIPT_ERR_EQUALVERIFY;
    }
    StackPushBool(stack, equal);
    return SCRIPT_OK;
}

// Number of operands an arithmetic operation takes from the stack.
size_t NumericArity(int opcode) {
    switch (opcode) {
    case OP_NEGATE:
    case OP_ABS:
    case OP_NOT:
    case OP_0NOTEQUAL:
    case OP_1ADD:
    case OP_1SUB:
        return 1;
    case OP_WITHIN:
        return MAX_NUMERIC_OPERANDS;
    default:
        return 2;
    }
}

int ExecNumericOp(int opcode, CEvalState& st) {
    ScriptStack& stack = *st.m_stack;
    size_t arity = NumericArity(opcode);
    if (!StackHas(stack, arity)) {
        return SCRIPT_ERR_STACK_UNDERFLOW;
    }
    // Operands are decoded in stack order: v[0] is the deepest one. All of
    // them are validated before anything is removed.
    int64 v[MAX_NUMERIC_OPERANDS];
    for (size_t i = 0; i < MAX_NUMERIC_OPERANDS; i++) {
        v[i] = 0;
    }
    for (size_t j = 0; j < arity; j++) {
        int offset = (int)j - (int)arity;
        if (!StackPeekNumber(stack, offset, v[j])) {
            return SCRIPT_ERR_NUMBER;
        }
    }
    StackDrop(stack, arity);
    int64 a = v[0];
    int64 b = v[1];
    int64 c = v[2];
    int64 result = 0;
    // Operands are at most four bytes long, so none of the results below
    // can leave the range of a 64-bit integer.
    switch (opcode) {
    case OP_ADD:
        result = a + b;
        break;
    case OP_SUB:
        result = a - b;
        break;
    case OP_NEGATE:
        result = -a;
        break;
    case OP_ABS:
        result = (a < 0) ? -a : a;
        break;
    case OP_NOT:
        result = (a == 0) ? 1 : 0;
        break;
    case OP_0NOTEQUAL:
        result = (a != 0) ? 1 : 0;
        break;
    case OP_1ADD:
        result = a + 1;
        break;
    case OP_1SUB:
        result = a - 1;
        break;
    case OP_BOOLAND:
        result = (a != 0 && b != 0) ? 1 : 0;
        break;
    case OP_BOOLOR:
        result = (a != 0 || b != 0) ? 1 : 0;
        break;
    case OP_NUMEQUAL:
        result = (a == b) ? 1 : 0;
        break;
    case OP_NUMEQUALVERIFY:
        return (a == b) ? SCRIPT_OK : SCRIPT_ERR_NUMEQUALVERIFY;
    case OP_NUMNOTEQUAL:
        result = (a != b) ? 1 : 0;
        break;
    case OP_LESSTHAN:
        result = (a < b) ? 1 : 0;
        break;
    case OP_GREATERTHAN:
        result = (a > b) ? 1 : 0;
        break;
    case OP_LESSTHANOREQUAL:
        result = (a <= b) ? 1 : 0;
        break;
    case OP_GREATERTHANOREQUAL:
        result = (a >= b) ? 1 : 0;
        break;
    case OP_MIN:
        result = (a < b) ? a : b;
        break;
    case OP_MAX:
        result = (a > b) ? a : b;
        break;
    case OP_WITHIN:
        // x min max: the lower bound is inclusive, the upper one is not.
        result = (b <= a && a < c) ? 1 : 0;
        break;
    default:
        return SCRIPT_ERR_BAD_OPCODE;
    }
    StackPushNumber(stack, result);
    return SCRIPT_OK;
}

int ExecHashOp(int opcode, CEvalState& st) {
    ScriptStack& stack = *st.m_stack;
    ByteVec input;
    if (!StackPop(stack, &input)) {
        return SCRIPT_ERR_STACK_UNDERFLOW;
    }
    ByteVec digest;
    if (opcode == OP_RIPEMD160) {
        digest.resize(RIPEMD160_OUTPUT_SIZE);
        Ripemd160(DataPtr(input), input.size(), &digest[0]);
    } else if (opcode == OP_SHA256) {
        digest.resize(SHA256_OUTPUT_SIZE);
        Sha256(DataPtr(input), input.size(), &digest[0]);
    } else if (opcode == OP_HASH160) {
        uint160 hash = Hash160(DataPtr(input), input.size());
        digest.assign(hash.begin(), hash.begin() + hash.size());
    } else {
        uint256 hash = Hash256(DataPtr(input), input.size());
        digest.assign(hash.begin(), hash.begin() + hash.size());
    }
    StackPush(stack, digest);
    return SCRIPT_OK;
}

int ExecCheckSig(int opcode, CEvalState& st) {
    ScriptStack& stack = *st.m_stack;
    if (!StackHas(stack, 2)) {
        return SCRIPT_ERR_STACK_UNDERFLOW;
    }
    ByteVec pubkey;
    ByteVec sig;
    StackPop(stack, &pubkey);
    StackPop(stack, &sig);
    bool ok = st.m_checker->CheckSig(sig, pubkey, CurrentSubscript(st));
    if (opcode == OP_CHECKSIGVERIFY) {
        return ok ? SCRIPT_OK : SCRIPT_ERR_CHECKSIGVERIFY;
    }
    StackPushBool(stack, ok);
    return SCRIPT_OK;
}

// Stack layout, deepest first: sig1 .. sigM M pub1 .. pubN N.
int ExecCheckMultiSig(int opcode, CEvalState& st) {
    ScriptStack& stack = *st.m_stack;
    if (!StackHas(stack, 1)) {
        return SCRIPT_ERR_STACK_UNDERFLOW;
    }
    int64 keyCount = 0;
    if (!StackPeekNumber(stack, -1, keyCount)) {
        return SCRIPT_ERR_NUMBER;
    }
    if (!ScriptKeyCountAllowed(keyCount)) {
        return SCRIPT_ERR_KEY_COUNT;
    }
    // Every key may cost one signature verification, so each of them is
    // charged as an operation.
    st.m_opCount += (unsigned int)keyCount;
    if (!ScriptOpCountAllowed(st.m_opCount)) {
        return SCRIPT_ERR_OP_COUNT;
    }
    size_t nKeys = (size_t)keyCount;
    if (!StackHas(stack, nKeys + MULTISIG_COUNT_ELEMENTS)) {
        return SCRIPT_ERR_STACK_UNDERFLOW;
    }
    int64 sigCount = 0;
    int sigCountOffset = -(int)(nKeys + MULTISIG_COUNT_ELEMENTS);
    if (!StackPeekNumber(stack, sigCountOffset, sigCount)) {
        return SCRIPT_ERR_NUMBER;
    }
    if (sigCount < 0 || sigCount > keyCount) {
        return SCRIPT_ERR_SIG_COUNT;
    }
    size_t nSigs = (size_t)sigCount;
    size_t total = nKeys + nSigs + MULTISIG_COUNT_ELEMENTS;
    if (!StackHas(stack, total)) {
        return SCRIPT_ERR_STACK_UNDERFLOW;
    }
    size_t sigBase = stack.size() - total;
    size_t keyBase = sigBase + nSigs + 1;
    CScript subscript = CurrentSubscript(st);

    // Signatures must appear in the order of the keys they belong to: each
    // key is tried once, and the walk stops as soon as the keys left over
    // cannot cover the signatures left over.
    size_t iSig = 0;
    size_t iKey = 0;
    while (iSig < nSigs && nSigs - iSig <= nKeys - iKey) {
        if (st.m_checker->CheckSig(stack[sigBase + iSig], stack[keyBase + iKey],
                                   subscript)) {
            iSig++;
        }
        iKey++;
    }
    bool ok = (iSig == nSigs);
    stack.resize(sigBase);
    if (opcode == OP_CHECKMULTISIGVERIFY) {
        return ok ? SCRIPT_OK : SCRIPT_ERR_CHECKMULTISIGVERIFY;
    }
    StackPushBool(stack, ok);
    return SCRIPT_OK;
}

// Runs one operation that is neither a push nor a conditional. pos is the
// offset just past the operation.
int ExecOp(int opcode, CEvalState& st, size_t pos) {
    ScriptStack& stack = *st.m_stack;
    if (opcode == OP_NEG1) {
        StackPushNumber(stack, -1);
        return SCRIPT_OK;
    }
    if (opcode >= OP_1 && opcode <= OP_16) {
        StackPushNumber(stack, (int64)(opcode - OP_1) + 1);
        return SCRIPT_OK;
    }
    if (opcode >= OP_DUP && opcode <= OP_IFDUP) {
        return ExecStackOp(opcode, st);
    }
    if (opcode >= OP_ADD && opcode <= OP_WITHIN) {
        return ExecNumericOp(opcode, st);
    }
    switch (opcode) {
    case OP_NOP:
        return SCRIPT_OK;
    case OP_VERIFY: {
        const ByteVec* top = StackTop(stack, -1);
        if (top == NULL) {
            return SCRIPT_ERR_STACK_UNDERFLOW;
        }
        if (!CastToBool(*top)) {
            return SCRIPT_ERR_VERIFY;
        }
        StackPop(stack, NULL);
        return SCRIPT_OK;
    }
    case OP_RETURN:
        return SCRIPT_ERR_OP_RETURN;
    case OP_EQUAL:
    case OP_EQUALVERIFY:
        return ExecEqualityOp(opcode, st);
    case OP_RIPEMD160:
    case OP_SHA256:
    case OP_HASH160:
    case OP_HASH256:
        return ExecHashOp(opcode, st);
    case OP_CHECKSIG:
    case OP_CHECKSIGVERIFY:
        return ExecCheckSig(opcode, st);
    case OP_CHECKMULTISIG:
    case OP_CHECKMULTISIGVERIFY:
        return ExecCheckMultiSig(opcode, st);
    case OP_CODESEPARATOR:
        st.m_codeStart = pos;
        return SCRIPT_OK;
    default:
        return SCRIPT_ERR_BAD_OPCODE;
    }
}

}

bool CastToBool(const ByteVec& value) {
    for (size_t i = 0; i < value.size(); i++) {
        if (value[i] != 0) {
            // Negative zero: only the sign bit of the last byte is set.
            if (i == value.size() - 1 && value[i] == NUMBER_SIGN_BIT) {
                return false;
            }
            return true;
        }
    }
    return false;
}

bool EvalScript(ScriptStack& stack, const CScript& script,
                const CSignatureChecker& checker, int* error) {
    if (error != NULL) {
        *error = SCRIPT_OK;
    }
    if (!ScriptSizeAllowed(script.Size())) {
        return Fail(error, SCRIPT_ERR_SCRIPT_SIZE);
    }
    CEvalState st;
    st.m_stack = &stack;
    st.m_script = &script;
    st.m_checker = &checker;
    st.m_codeStart = 0;
    st.m_opCount = 0;

    size_t pos = 0;
    int opcode = OP_INVALID;
    ByteVec data;
    while (pos < script.Size()) {
        bool executing = IsExecuting(st.m_cond);
        if (!script.GetOp(pos, opcode, data)) {
            return Fail(error, SCRIPT_ERR_TRUNCATED);
        }
        if (opcode <= OP_PUSHLEN4) {
            // The size rule holds for the script as written, so it is
            // applied in skipped branches as well.
            if (!ScriptElementSizeAllowed(data.size())) {
                return Fail(error, SCRIPT_ERR_PUSH_SIZE);
            }
            if (executing) {
                StackPush(stack, data);
            }
        } else {
            if (opcode > OP_16) {
                st.m_opCount++;
                if (!ScriptOpCountAllowed(st.m_opCount)) {
                    return Fail(error, SCRIPT_ERR_OP_COUNT);
                }
            }
            int code = SCRIPT_OK;
            if (opcode >= OP_IF && opcode <= OP_ENDIF) {
                code = ExecConditional(opcode, st, executing);
            } else if (executing) {
                code = ExecOp(opcode, st, pos);
            }
            if (code != SCRIPT_OK) {
                return Fail(error, code);
            }
        }
        if (!ScriptStackDepthAllowed(stack.size(), st.m_alt.size())) {
            return Fail(error, SCRIPT_ERR_STACK_SIZE);
        }
    }
    if (!st.m_cond.empty()) {
        return Fail(error, SCRIPT_ERR_UNBALANCED_CONDITIONAL);
    }
    return true;
}

bool VerifyScript(const CScript& scriptSig, const CScript& scriptPubKey,
                  const CSignatureChecker& checker, int* error) {
    if (error != NULL) {
        *error = SCRIPT_OK;
    }
    // An input script that could run operations would let the spender
    // rewrite the stack the output script sees in ways that are hard to
    // reason about; only data is accepted there.
    if (!scriptSig.IsPushOnly()) {
        return Fail(error, SCRIPT_ERR_SIG_PUSHONLY);
    }
    ScriptStack stack;
    if (!EvalScript(stack, scriptSig, checker, error)) {
        return false;
    }
    if (!EvalScript(stack, scriptPubKey, checker, error)) {
        return false;
    }
    const ByteVec* top = StackTop(stack, -1);
    if (top == NULL || !CastToBool(*top)) {
        return Fail(error, SCRIPT_ERR_EVAL_FALSE);
    }
    return true;
}

const char* ScriptErrorString(int error) {
    if (error < 0 || error >= SCRIPT_ERR_COUNT) {
        return SCRIPT_ERROR_UNKNOWN_TEXT;
    }
    return SCRIPT_ERROR_TEXT[error];
}
// drop tx relay filter in the RPC path
// clean up script cache on shutdown
