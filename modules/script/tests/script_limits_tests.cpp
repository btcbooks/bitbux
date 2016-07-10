#include "harness.h"

#include <string>

#include "core_limits.h"
#include "core_script_number.h"
#include "encoding_hex.h"
#include "script_interpreter.h"
#include "script_limits.h"
#include "script_opcodes.h"
#include "script_parser.h"
#include "script_script.h"
#include "script_signature_checker.h"
#include "script_stack.h"
#include "util_log.h"

namespace {

const int PARSE_FAILED = -1;

int RunScript(const CScript& script, ScriptStack& stack) {
    CNullSignatureChecker checker;
    int error = SCRIPT_OK;
    bool ok = EvalScript(stack, script, checker, &error);
    BB_CHECK(ok == (error == SCRIPT_OK));
    return error;
}

int ErrorOfScript(const CScript& script) {
    ScriptStack stack;
    return RunScript(script, stack);
}

int ErrorOf(const char* text) {
    CScript script;
    std::string parseError;
    if (!ParseScript(text, script, &parseError)) {
        BB_CHECK_EQUAL_STR(parseError, "");
        return PARSE_FAILED;
    }
    return ErrorOfScript(script);
}

// Final stack as text: hex per element, "." for an empty element.
std::string StackOf(const char* text) {
    CScript script;
    std::string parseError;
    if (!ParseScript(text, script, &parseError)) {
        return std::string("PARSE ") + parseError;
    }
    ScriptStack stack;
    int error = RunScript(script, stack);
    if (error != SCRIPT_OK) {
        return StrFormat("ERR %d", error);
    }
    std::string out;
    for (size_t i = 0; i < stack.size(); i++) {
        if (i > 0) {
            out += " ";
        }
        out += stack[i].empty() ? std::string(".") : HexEncode(stack[i]);
    }
    return out;
}

// A script made of count copies of one opcode.
CScript Repeated(int opcode, size_t count) {
    CScript script;
    for (size_t i = 0; i < count; i++) {
        script.PushOp(opcode);
    }
    return script;
}

ByteVec Bytes2(unsigned char a, unsigned char b) {
    ByteVec out;
    out.push_back(a);
    out.push_back(b);
    return out;
}

}

BB_TEST(script_conditional_basic) {
    BB_CHECK_EQUAL_STR(StackOf("1 IF 2 ELSE 3 ENDIF"), "02");
    BB_CHECK_EQUAL_STR(StackOf("0 IF 2 ELSE 3 ENDIF"), "03");
    BB_CHECK_EQUAL_STR(StackOf("1 NOTIF 2 ELSE 3 ENDIF"), "03");
    BB_CHECK_EQUAL_STR(StackOf("0 NOTIF 2 ELSE 3 ENDIF"), "02");
    BB_CHECK_EQUAL_STR(StackOf("1 IF 2 ENDIF"), "02");
    BB_CHECK_EQUAL_STR(StackOf("0 IF 2 ENDIF"), "");
    BB_CHECK_EQUAL_STR(StackOf("0 NOTIF 2 ENDIF"), "02");
    BB_CHECK_EQUAL_STR(StackOf("1 IF ENDIF"), "");
    BB_CHECK_EQUAL_STR(StackOf("1 IF ELSE ENDIF 9"), "09");

    // The condition is consumed; what was below it stays.
    BB_CHECK_EQUAL_STR(StackOf("7 1 IF 2 ENDIF"), "07 02");

    // Any true value takes the branch, any form of zero does not.
    BB_CHECK_EQUAL_STR(StackOf("5 IF 1 ENDIF 2"), "01 02");
    BB_CHECK_EQUAL_STR(StackOf("-1 IF 1 ENDIF 2"), "01 02");
    BB_CHECK_EQUAL_STR(StackOf("0x80 IF 1 ENDIF 2"), "02");
    BB_CHECK_EQUAL_STR(StackOf("0x0000 IF 1 ENDIF 2"), "02");

    // Each further OP_ELSE flips the branch again.
    BB_CHECK_EQUAL_STR(StackOf("1 IF 2 ELSE 3 ELSE 4 ENDIF"), "02 04");
    BB_CHECK_EQUAL_STR(StackOf("0 IF 2 ELSE 3 ELSE 4 ENDIF"), "03");
}

BB_TEST(script_conditional_nested) {
    BB_CHECK_EQUAL_STR(StackOf("1 IF 1 IF 5 ELSE 6 ENDIF ELSE 7 ENDIF"), "05");
    BB_CHECK_EQUAL_STR(StackOf("1 IF 0 IF 5 ELSE 6 ENDIF ELSE 7 ENDIF"), "06");
    // In a skipped branch the inner conditional neither reads the stack
    // nor runs either of its sides.
    BB_CHECK_EQUAL_STR(StackOf("0 IF 1 IF 5 ELSE 6 ENDIF ELSE 7 ENDIF"), "07");
    BB_CHECK_EQUAL_STR(StackOf("0 IF 0 IF 5 ELSE 6 ENDIF ENDIF 9"), "09");
    BB_CHECK_EQUAL_STR(StackOf("0 IF IF IF ENDIF ENDIF ENDIF 9"), "09");
    BB_CHECK_EQUAL_STR(StackOf("0 IF NOTIF 5 ELSE 6 ENDIF ENDIF 9"), "09");

    BB_CHECK_EQUAL_STR(
        StackOf("1 IF 1 IF 1 IF 4 ENDIF 5 ENDIF 6 ELSE 0 IF 8 ENDIF ENDIF"), "04 05 06");
    BB_CHECK_EQUAL_STR(
        StackOf("1 1 0 IF 2 ELSE IF IF 3 ELSE 4 ENDIF ELSE 5 ENDIF ENDIF"), "03");
    BB_CHECK_EQUAL_STR(
        StackOf("0 1 0 IF 2 ELSE IF IF 3 ELSE 4 ENDIF ELSE 5 ENDIF ENDIF"), "04");
    BB_CHECK_EQUAL_STR(
        StackOf("0 0 IF 2 ELSE IF 3 ELSE 5 ENDIF ENDIF"), "05");
}

BB_TEST(script_conditional_unbalanced) {
    BB_CHECK(ErrorOf("1 IF") == SCRIPT_ERR_UNBALANCED_CONDITIONAL);
    BB_CHECK(ErrorOf("0 IF") == SCRIPT_ERR_UNBALANCED_CONDITIONAL);
    BB_CHECK(ErrorOf("1 NOTIF") == SCRIPT_ERR_UNBALANCED_CONDITIONAL);
    BB_CHECK(ErrorOf("1 IF 2 ELSE") == SCRIPT_ERR_UNBALANCED_CONDITIONAL);
    BB_CHECK(ErrorOf("1 IF 1 IF ENDIF") == SCRIPT_ERR_UNBALANCED_CONDITIONAL);
    BB_CHECK(ErrorOf("0 IF 1 IF ENDIF") == SCRIPT_ERR_UNBALANCED_CONDITIONAL);
    BB_CHECK(ErrorOf("ENDIF") == SCRIPT_ERR_UNBALANCED_CONDITIONAL);
    BB_CHECK(ErrorOf("ELSE") == SCRIPT_ERR_UNBALANCED_CONDITIONAL);
    BB_CHECK(ErrorOf("1 ELSE ENDIF") == SCRIPT_ERR_UNBALANCED_CONDITIONAL);
    BB_CHECK(ErrorOf("1 IF ENDIF ENDIF") == SCRIPT_ERR_UNBALANCED_CONDITIONAL);
    BB_CHECK(ErrorOf("1 IF ENDIF ELSE") == SCRIPT_ERR_UNBALANCED_CONDITIONAL);

    // An executed OP_IF needs its condition.
    BB_CHECK(ErrorOf("IF ENDIF") == SCRIPT_ERR_STACK_UNDERFLOW);
    BB_CHECK(ErrorOf("NOTIF ENDIF") == SCRIPT_ERR_STACK_UNDERFLOW);
    BB_CHECK(ErrorOf("1 IF IF ENDIF ENDIF") == SCRIPT_ERR_STACK_UNDERFLOW);
}

BB_TEST(script_conditional_skipped_branch_is_inert) {
    BB_CHECK_EQUAL_STR(StackOf("0 IF RETURN ENDIF 1"), "01");
    BB_CHECK_EQUAL_STR(StackOf("0 IF VERIFY DROP ADD FROMALT CHECKSIG ENDIF 1"), "01");
    BB_CHECK_EQUAL_STR(StackOf("1 IF 1 ELSE RETURN ENDIF"), "01");
    BB_CHECK_EQUAL_STR(StackOf("0 IF 0x0000000001 1ADD ENDIF 1"), "01");
    BB_CHECK(ErrorOf("1 IF RETURN ENDIF") == SCRIPT_ERR_OP_RETURN);
    BB_CHECK(ErrorOf("0 IF 1 ELSE RETURN ENDIF") == SCRIPT_ERR_OP_RETURN);
    BB_CHECK(ErrorOf("0 NOTIF DROP ENDIF") == SCRIPT_ERR_STACK_UNDERFLOW);

    // A push cut off by the end of the script fails even when skipped:
    // OP_FALSE OP_IF, then a push of five bytes holding one.
    ByteVec bytes;
    bytes.push_back((unsigned char)OP_FALSE);
    bytes.push_back((unsigned char)OP_IF);
    bytes.push_back(0x05);
    bytes.push_back(0x01);
    BB_CHECK(ErrorOfScript(CScript(bytes)) == SCRIPT_ERR_TRUNCATED);
}

BB_TEST(script_limits_truncated_pushes) {
    BB_CHECK(ErrorOfScript(CScript(Bytes2(0x02, 0x01))) == SCRIPT_ERR_TRUNCATED);
    BB_CHECK(ErrorOfScript(CScript(ByteVec(1, (unsigned char)OP_PUSHLEN1))) ==
             SCRIPT_ERR_TRUNCATED);
    BB_CHECK(ErrorOfScript(CScript(Bytes2((unsigned char)OP_PUSHLEN1, 0x01))) ==
             SCRIPT_ERR_TRUNCATED);
    BB_CHECK(ErrorOfScript(CScript(Bytes2((unsigned char)OP_PUSHLEN2, 0x01))) ==
             SCRIPT_ERR_TRUNCATED);
    BB_CHECK(ErrorOfScript(CScript(Bytes2((unsigned char)OP_PUSHLEN4, 0x00))) ==
             SCRIPT_ERR_TRUNCATED);
    BB_CHECK(ErrorOfScript(CScript(ByteVec(1, 0x4b))) == SCRIPT_ERR_TRUNCATED);

    // Work done before the cut does not rescue the script.
    ByteVec bytes;
    bytes.push_back((unsigned char)OP_1);
    bytes.push_back(0x03);
    bytes.push_back(0xaa);
    ScriptStack stack;
    BB_CHECK(RunScript(CScript(bytes), stack) == SCRIPT_ERR_TRUNCATED);

    // The same push forms with all their bytes present are fine.
    ByteVec whole;
    whole.push_back((unsigned char)OP_PUSHLEN1);
    whole.push_back(0x01);
    whole.push_back(0xaa);
    whole.push_back((unsigned char)OP_PUSHLEN2);
    whole.push_back(0x01);
    whole.push_back(0x00);
    whole.push_back(0xbb);
    whole.push_back((unsigned char)OP_PUSHLEN4);
    whole.push_back(0x01);
    whole.push_back(0x00);
    whole.push_back(0x00);
    whole.push_back(0x00);
    whole.push_back(0xcc);
    whole.push_back((unsigned char)OP_PUSHLEN1);
    whole.push_back(0x00);
    ScriptStack wholeStack;
    BB_CHECK(RunScript(CScript(whole), wholeStack) == SCRIPT_OK);
    BB_CHECK(wholeStack.size() == 4);
    BB_CHECK(wholeStack[0] == ByteVec(1, 0xaa));
    BB_CHECK(wholeStack[1] == ByteVec(1, 0xbb));
    BB_CHECK(wholeStack[2] == ByteVec(1, 0xcc));
    BB_CHECK(wholeStack[3].empty());
}

BB_TEST(script_limits_script_size) {
    // OP_FALSE OP_IF <filler> OP_ENDIF OP_1: the filler is never run and
    // consists of constants, so only the size limit is in play.
    const size_t overhead = 4;
    for (size_t extra = 0; extra < 2; extra++) {
        size_t total = MAX_SCRIPT_SIZE + extra;
        CScript script;
        script.PushOp(OP_FALSE).PushOp(OP_IF);
        script.Append(Repeated(OP_1, total - overhead));
        script.PushOp(OP_ENDIF).PushOp(OP_1);
        BB_CHECK(script.Size() == total);
        ScriptStack stack;
        int error = RunScript(script, stack);
        if (extra == 0) {
            BB_CHECK(error == SCRIPT_OK);
            BB_CHECK(stack.size() == 1);
        } else {
            BB_CHECK(error == SCRIPT_ERR_SCRIPT_SIZE);
            // Refused before the first operation.
            BB_CHECK(stack.empty());
        }
    }
}

BB_TEST(script_limits_element_size) {
    CScript atLimit;
    atLimit.PushData(ByteVec(MAX_SCRIPT_ELEMENT_SIZE, 0x01));
    ScriptStack stack;
    BB_CHECK(RunScript(atLimit, stack) == SCRIPT_OK);
    BB_CHECK(stack.size() == 1);
    BB_CHECK(stack[0].size() == MAX_SCRIPT_ELEMENT_SIZE);

    CScript overLimit;
    overLimit.PushData(ByteVec(MAX_SCRIPT_ELEMENT_SIZE + 1, 0x01));
    BB_CHECK(ErrorOfScript(overLimit) == SCRIPT_ERR_PUSH_SIZE);

    // The rule applies to pushes in skipped branches too.
    CScript skippedAtLimit;
    skippedAtLimit.PushOp(OP_FALSE).PushOp(OP_IF);
    skippedAtLimit.PushData(ByteVec(MAX_SCRIPT_ELEMENT_SIZE, 0x01));
    skippedAtLimit.PushOp(OP_ENDIF).PushOp(OP_1);
    BB_CHECK(ErrorOfScript(skippedAtLimit) == SCRIPT_OK);

    CScript skippedOverLimit;
    skippedOverLimit.PushOp(OP_FALSE).PushOp(OP_IF);
    skippedOverLimit.PushData(ByteVec(MAX_SCRIPT_ELEMENT_SIZE + 1, 0x01));
    skippedOverLimit.PushOp(OP_ENDIF).PushOp(OP_1);
    BB_CHECK(ErrorOfScript(skippedOverLimit) == SCRIPT_ERR_PUSH_SIZE);
}

BB_TEST(script_limits_op_count) {
    CScript atLimit;
    atLimit.PushOp(OP_1).Append(Repeated(OP_NOP, MAX_SCRIPT_OPS));
    BB_CHECK(ErrorOfScript(atLimit) == SCRIPT_OK);

    CScript overLimit;
    overLimit.PushOp(OP_1).Append(Repeated(OP_NOP, MAX_SCRIPT_OPS + 1));
    BB_CHECK(ErrorOfScript(overLimit) == SCRIPT_ERR_OP_COUNT);

    // Skipped operations count as well; OP_IF and OP_ENDIF are two of them.
    CScript skippedAtLimit;
    skippedAtLimit.PushOp(OP_FALSE).PushOp(OP_IF);
    skippedAtLimit.Append(Repeated(OP_NOP, MAX_SCRIPT_OPS - 2));
    skippedAtLimit.PushOp(OP_ENDIF);
    BB_CHECK(ErrorOfScript(skippedAtLimit) == SCRIPT_OK);

    CScript skippedOverLimit;
    skippedOverLimit.PushOp(OP_FALSE).PushOp(OP_IF);
    skippedOverLimit.Append(Repeated(OP_NOP, MAX_SCRIPT_OPS - 1));
    skippedOverLimit.PushOp(OP_ENDIF);
    BB_CHECK(ErrorOfScript(skippedOverLimit) == SCRIPT_ERR_OP_COUNT);

    // Pushes and constants up to OP_16 are free.
    CScript constants;
    constants.Append(Repeated(OP_16, MAX_SCRIPT_OPS + 50));
    constants.Append(Repeated(OP_NEG1, 50));
    constants.Append(Repeated(OP_FALSE, 50));
    BB_CHECK(ErrorOfScript(constants) == SCRIPT_OK);

    // Unassigned bytes in a skipped branch still use up the budget.
    CScript skippedUnknown;
    skippedUnknown.PushOp(OP_FALSE).PushOp(OP_IF);
    skippedUnknown.Append(Repeated(0xc0, MAX_SCRIPT_OPS - 1));
    skippedUnknown.PushOp(OP_ENDIF);
    BB_CHECK(ErrorOfScript(skippedUnknown) == SCRIPT_ERR_OP_COUNT);
}

BB_TEST(script_limits_stack_depth) {
    ScriptStack stack;
    BB_CHECK(RunScript(Repeated(OP_1, MAX_SCRIPT_STACK_DEPTH), stack) == SCRIPT_OK);
    BB_CHECK(stack.size() == MAX_SCRIPT_STACK_DEPTH);

    BB_CHECK(ErrorOfScript(Repeated(OP_1, MAX_SCRIPT_STACK_DEPTH + 1)) ==
             SCRIPT_ERR_STACK_SIZE);

    // Data pushes are bound by the same limit as constants.
    CScript pushes;
    for (size_t i = 0; i < MAX_SCRIPT_STACK_DEPTH + 1; i++) {
        pushes.PushData(ByteVec(2, 0x07));
    }
    BB_CHECK(ErrorOfScript(pushes) == SCRIPT_ERR_STACK_SIZE);

    // Both stacks count together: 511 + 1 on the alternate stack is the
    // limit, and one more element anywhere is too many.
    CScript combined = Repeated(OP_1, MAX_SCRIPT_STACK_DEPTH - 1);
    combined.PushOp(OP_TOALT).PushOp(OP_1);
    ScriptStack combinedStack;
    BB_CHECK(RunScript(combined, combinedStack) == SCRIPT_OK);
    BB_CHECK(combinedStack.size() == MAX_SCRIPT_STACK_DEPTH - 1);

    CScript combinedOver(combined);
    combinedOver.PushOp(OP_1);
    BB_CHECK(ErrorOfScript(combinedOver) == SCRIPT_ERR_STACK_SIZE);

    // Elements already on the stack when the script starts count.
    ScriptStack full(MAX_SCRIPT_STACK_DEPTH, ByteVec(1, 0x01));
    BB_CHECK(RunScript(Repeated(OP_NOP, 1), full) == SCRIPT_OK);
    BB_CHECK(RunScript(Repeated(OP_DROP, 1).PushOp(OP_1), full) == SCRIPT_OK);
    BB_CHECK(RunScript(Repeated(OP_DUP, 1), full) == SCRIPT_ERR_STACK_SIZE);
}

BB_TEST(script_limits_predicates) {
    BB_CHECK(ScriptSizeAllowed(0));
    BB_CHECK(ScriptSizeAllowed(MAX_SCRIPT_SIZE));
    BB_CHECK(!ScriptSizeAllowed(MAX_SCRIPT_SIZE + 1));

    BB_CHECK(ScriptElementSizeAllowed(0));
    BB_CHECK(ScriptElementSizeAllowed(MAX_SCRIPT_ELEMENT_SIZE));
    BB_CHECK(!ScriptElementSizeAllowed(MAX_SCRIPT_ELEMENT_SIZE + 1));

    BB_CHECK(ScriptOpCountAllowed(0));
    BB_CHECK(ScriptOpCountAllowed(MAX_SCRIPT_OPS));
    BB_CHECK(!ScriptOpCountAllowed(MAX_SCRIPT_OPS + 1));

    BB_CHECK(ScriptStackDepthAllowed(0, 0));
    BB_CHECK(ScriptStackDepthAllowed(MAX_SCRIPT_STACK_DEPTH, 0));
    BB_CHECK(ScriptStackDepthAllowed(0, MAX_SCRIPT_STACK_DEPTH));
    BB_CHECK(ScriptStackDepthAllowed(MAX_SCRIPT_STACK_DEPTH - 1, 1));
    BB_CHECK(!ScriptStackDepthAllowed(MAX_SCRIPT_STACK_DEPTH + 1, 0));
    BB_CHECK(!ScriptStackDepthAllowed(0, MAX_SCRIPT_STACK_DEPTH + 1));
    BB_CHECK(!ScriptStackDepthAllowed(MAX_SCRIPT_STACK_DEPTH, 1));
    BB_CHECK(!ScriptStackDepthAllowed(1, MAX_SCRIPT_STACK_DEPTH));
    // Huge values must not wrap around into the allowed range.
    BB_CHECK(!ScriptStackDepthAllowed((size_t)-1, 1));
    BB_CHECK(!ScriptStackDepthAllowed(1, (size_t)-1));
    BB_CHECK(!ScriptStackDepthAllowed((size_t)-1, (size_t)-1));

    BB_CHECK(ScriptKeyCountAllowed(0));
    BB_CHECK(ScriptKeyCountAllowed(MAX_MULTISIG_KEYS));
    BB_CHECK(!ScriptKeyCountAllowed((int64)MAX_MULTISIG_KEYS + 1));
    BB_CHECK(!ScriptKeyCountAllowed(-1));
}

BB_TEST(script_stack_access_helpers) {
    ScriptStack stack;
    BB_CHECK(StackHas(stack, 0));
    BB_CHECK(!StackHas(stack, 1));
    BB_CHECK(StackTop(stack, -1) == NULL);
    BB_CHECK(StackTop(stack, 0) == NULL);
    BB_CHECK(!StackPop(stack, NULL));
    BB_CHECK(StackDrop(stack, 0));
    BB_CHECK(!StackDrop(stack, 1));
    BB_CHECK(!StackRemove(stack, -1, NULL));
    BB_CHECK(!StackSwap(stack, -1, -2));

    StackPush(stack, ByteVec(1, 0x0a));
    StackPush(stack, ByteVec(1, 0x0b));
    StackPush(stack, ByteVec(1, 0x0c));
    BB_CHECK(StackHas(stack, 3));
    BB_CHECK(!StackHas(stack, 4));
    BB_CHECK(*StackTop(stack, -1) == ByteVec(1, 0x0c));
    BB_CHECK(*StackTop(stack, -3) == ByteVec(1, 0x0a));
    // Offsets outside the stack on either side.
    BB_CHECK(StackTop(stack, -4) == NULL);
    BB_CHECK(StackTop(stack, 0) == NULL);
    BB_CHECK(StackTop(stack, 1) == NULL);
    BB_CHECK(StackTop(stack, -2147483647 - 1) == NULL);

    BB_CHECK(StackSwap(stack, -1, -3));
    BB_CHECK(*StackTop(stack, -1) == ByteVec(1, 0x0a));
    BB_CHECK(*StackTop(stack, -3) == ByteVec(1, 0x0c));
    BB_CHECK(StackSwap(stack, -2, -2));
    BB_CHECK(*StackTop(stack, -2) == ByteVec(1, 0x0b));
    BB_CHECK(!StackSwap(stack, -1, -4));
    BB_CHECK(!StackSwap(stack, 0, -1));

    ByteVec taken;
    BB_CHECK(StackRemove(stack, -2, &taken));
    BB_CHECK(taken == ByteVec(1, 0x0b));
    BB_CHECK(stack.size() == 2);
    BB_CHECK(!StackRemove(stack, -3, &taken));
    BB_CHECK(!StackRemove(stack, 0, &taken));
    BB_CHECK(stack.size() == 2);

    BB_CHECK(StackPop(stack, &taken));
    BB_CHECK(taken == ByteVec(1, 0x0a));
    BB_CHECK(!StackDrop(stack, 2));
    BB_CHECK(stack.size() == 1);
    BB_CHECK(StackDrop(stack, 1));
    BB_CHECK(stack.empty());
}

BB_TEST(script_stack_value_helpers) {
    ScriptStack stack;
    StackPushBool(stack, true);
    StackPushBool(stack, false);
    BB_CHECK(stack[0] == ByteVec(1, 0x01));
    BB_CHECK(stack[1].empty());
    BB_CHECK(CastToBool(stack[0]));
    BB_CHECK(!CastToBool(stack[1]));

    StackPushNumber(stack, 0);
    StackPushNumber(stack, -1);
    StackPushNumber(stack, 300);
    BB_CHECK(stack[2].empty());
    BB_CHECK(stack[3] == ByteVec(1, 0x81));
    BB_CHECK(stack[4] == CScriptNum(300).GetBytes());

    int64 value = 77;
    BB_CHECK(StackPeekNumber(stack, -1, value));
    BB_CHECK(value == 300);
    BB_CHECK(StackPeekNumber(stack, -2, value));
    BB_CHECK(value == -1);
    BB_CHECK(StackPeekNumber(stack, -3, value));
    BB_CHECK(value == 0);
    BB_CHECK(!StackPeekNumber(stack, -6, value));
    BB_CHECK(!StackPeekNumber(stack, 0, value));

    // Five bytes are too long for an operand; the value is left alone.
    value = 77;
    StackPush(stack, ByteVec(SCRIPT_NUMBER_MAX_LENGTH + 1, 0x01));
    BB_CHECK(!StackPeekNumber(stack, -1, value));
    BB_CHECK(value == 77);
    // Peeking never changes the stack.
    BB_CHECK(stack.size() == 6);
}
// trim mempool eviction path
