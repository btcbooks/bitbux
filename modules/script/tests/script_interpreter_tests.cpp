#include "harness.h"

#include <string>

#include "core_script_number.h"
#include "core_uint256.h"
#include "crypto_hash160.h"
#include "crypto_ripemd160.h"
#include "crypto_sha256.h"
#include "crypto_sha256d.h"
#include "encoding_hex.h"
#include "script_interpreter.h"
#include "script_opcodes.h"
#include "script_parser.h"
#include "script_script.h"
#include "script_signature_checker.h"
#include "util_log.h"

namespace {

const int PARSE_FAILED = -1;
const int OPCODE_SPACE = 256;

// Parses and runs a script on an empty stack without a transaction context.
// Returns the interpreter error code, or PARSE_FAILED.
int Run(const char* text, ScriptStack& stack) {
    CScript script;
    std::string parseError;
    if (!ParseScript(text, script, &parseError)) {
        BB_CHECK_EQUAL_STR(parseError, "");
        return PARSE_FAILED;
    }
    CNullSignatureChecker checker;
    int error = SCRIPT_OK;
    bool ok = EvalScript(stack, script, checker, &error);
    // The return value and the error code must always agree.
    BB_CHECK(ok == (error == SCRIPT_OK));
    return error;
}

int ErrorOf(const char* text) {
    ScriptStack stack;
    return Run(text, stack);
}

// Final stack as text, deepest element first: hex per element, "." for an
// empty element, "ERR <code>" when the script fails.
std::string StackOf(const char* text) {
    ScriptStack stack;
    int error = Run(text, stack);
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

// The script succeeds and leaves exactly one element: the given number.
bool LeavesNumber(const char* text, int64 expected) {
    ScriptStack stack;
    if (Run(text, stack) != SCRIPT_OK || stack.size() != 1) {
        return false;
    }
    return stack[0] == CScriptNum(expected).GetBytes();
}

ByteVec Text(const char* text) {
    std::string s(text);
    return ByteVec(s.begin(), s.end());
}

}

BB_TEST(script_interpreter_constants) {
    BB_CHECK_EQUAL_STR(StackOf(""), "");
    BB_CHECK_EQUAL_STR(StackOf("0"), ".");
    BB_CHECK_EQUAL_STR(StackOf("-1"), "81");
    BB_CHECK_EQUAL_STR(StackOf("1 2 15 16"), "01 02 0f 10");
    BB_CHECK_EQUAL_STR(StackOf("17 0xdeadbeef 'A'"), "11 deadbeef 41");
    BB_CHECK_EQUAL_STR(StackOf("1 NOP"), "01");
    BB_CHECK(ErrorOf("NOP") == SCRIPT_OK);
}

BB_TEST(script_interpreter_stack_dup_drop_swap_over_rot) {
    BB_CHECK_EQUAL_STR(StackOf("5 DUP"), "05 05");
    BB_CHECK_EQUAL_STR(StackOf("0 DUP"), ". .");
    BB_CHECK(ErrorOf("DUP") == SCRIPT_ERR_STACK_UNDERFLOW);

    BB_CHECK_EQUAL_STR(StackOf("1 2 DROP"), "01");
    BB_CHECK_EQUAL_STR(StackOf("1 DROP"), "");
    BB_CHECK(ErrorOf("DROP") == SCRIPT_ERR_STACK_UNDERFLOW);

    BB_CHECK_EQUAL_STR(StackOf("1 2 SWAP"), "02 01");
    BB_CHECK_EQUAL_STR(StackOf("9 1 2 SWAP"), "09 02 01");
    BB_CHECK(ErrorOf("1 SWAP") == SCRIPT_ERR_STACK_UNDERFLOW);
    BB_CHECK(ErrorOf("SWAP") == SCRIPT_ERR_STACK_UNDERFLOW);

    BB_CHECK_EQUAL_STR(StackOf("1 2 OVER"), "01 02 01");
    BB_CHECK(ErrorOf("1 OVER") == SCRIPT_ERR_STACK_UNDERFLOW);

    BB_CHECK_EQUAL_STR(StackOf("1 2 3 ROT"), "02 03 01");
    BB_CHECK_EQUAL_STR(StackOf("9 1 2 3 ROT"), "09 02 03 01");
    BB_CHECK(ErrorOf("1 2 ROT") == SCRIPT_ERR_STACK_UNDERFLOW);
}

BB_TEST(script_interpreter_stack_pick_roll) {
    // The index is taken off first; 0 then names the top.
    BB_CHECK_EQUAL_STR(StackOf("1 2 3 0 PICK"), "01 02 03 03");
    BB_CHECK_EQUAL_STR(StackOf("1 2 3 1 PICK"), "01 02 03 02");
    BB_CHECK_EQUAL_STR(StackOf("1 2 3 2 PICK"), "01 02 03 01");
    BB_CHECK(ErrorOf("1 2 3 3 PICK") == SCRIPT_ERR_STACK_UNDERFLOW);
    BB_CHECK(ErrorOf("1 2 3 -1 PICK") == SCRIPT_ERR_STACK_UNDERFLOW);
    BB_CHECK(ErrorOf("0 PICK") == SCRIPT_ERR_STACK_UNDERFLOW);
    BB_CHECK(ErrorOf("PICK") == SCRIPT_ERR_STACK_UNDERFLOW);
    BB_CHECK(ErrorOf("1 0x0000000001 PICK") == SCRIPT_ERR_NUMBER);

    BB_CHECK_EQUAL_STR(StackOf("1 2 3 0 ROLL"), "01 02 03");
    BB_CHECK_EQUAL_STR(StackOf("1 2 3 1 ROLL"), "01 03 02");
    BB_CHECK_EQUAL_STR(StackOf("1 2 3 2 ROLL"), "02 03 01");
    BB_CHECK(ErrorOf("1 2 3 3 ROLL") == SCRIPT_ERR_STACK_UNDERFLOW);
    BB_CHECK(ErrorOf("1 2 3 -1 ROLL") == SCRIPT_ERR_STACK_UNDERFLOW);
    BB_CHECK(ErrorOf("ROLL") == SCRIPT_ERR_STACK_UNDERFLOW);
    BB_CHECK(ErrorOf("1 0x0000000001 ROLL") == SCRIPT_ERR_NUMBER);
}

BB_TEST(script_interpreter_stack_depth_size_nip_tuck) {
    BB_CHECK_EQUAL_STR(StackOf("DEPTH"), ".");
    BB_CHECK_EQUAL_STR(StackOf("7 7 DEPTH"), "07 07 02");

    // OP_SIZE leaves the measured element in place.
    BB_CHECK_EQUAL_STR(StackOf("0 SIZE"), ". .");
    BB_CHECK_EQUAL_STR(StackOf("0x010203 SIZE"), "010203 03");
    BB_CHECK(ErrorOf("SIZE") == SCRIPT_ERR_STACK_UNDERFLOW);

    BB_CHECK_EQUAL_STR(StackOf("1 2 NIP"), "02");
    BB_CHECK(ErrorOf("1 NIP") == SCRIPT_ERR_STACK_UNDERFLOW);

    BB_CHECK_EQUAL_STR(StackOf("1 2 TUCK"), "02 01 02");
    BB_CHECK(ErrorOf("1 TUCK") == SCRIPT_ERR_STACK_UNDERFLOW);
}

BB_TEST(script_interpreter_stack_pairs_alt_ifdup) {
    BB_CHECK_EQUAL_STR(StackOf("1 2 2DUP"), "01 02 01 02");
    BB_CHECK(ErrorOf("1 2DUP") == SCRIPT_ERR_STACK_UNDERFLOW);

    BB_CHECK_EQUAL_STR(StackOf("1 2 3 2DROP"), "01");
    BB_CHECK(ErrorOf("1 2DROP") == SCRIPT_ERR_STACK_UNDERFLOW);
    BB_CHECK(ErrorOf("2DROP") == SCRIPT_ERR_STACK_UNDERFLOW);

    BB_CHECK_EQUAL_STR(StackOf("1 2 TOALT 3 FROMALT"), "01 03 02");
    // The alternate stack is last in, first out.
    BB_CHECK_EQUAL_STR(StackOf("1 2 TOALT TOALT FROMALT FROMALT"), "01 02");
    BB_CHECK(ErrorOf("TOALT") == SCRIPT_ERR_STACK_UNDERFLOW);
    BB_CHECK(ErrorOf("FROMALT") == SCRIPT_ERR_ALTSTACK_UNDERFLOW);
    BB_CHECK(ErrorOf("1 TOALT FROMALT FROMALT") == SCRIPT_ERR_ALTSTACK_UNDERFLOW);
    // Elements left on the alternate stack are simply discarded.
    BB_CHECK_EQUAL_STR(StackOf("1 2 TOALT"), "01");

    BB_CHECK_EQUAL_STR(StackOf("1 IFDUP"), "01 01");
    BB_CHECK_EQUAL_STR(StackOf("0 IFDUP"), ".");
    BB_CHECK_EQUAL_STR(StackOf("0x80 IFDUP"), "80");
    BB_CHECK(ErrorOf("IFDUP") == SCRIPT_ERR_STACK_UNDERFLOW);
}

BB_TEST(script_interpreter_verify_return_equal) {
    BB_CHECK_EQUAL_STR(StackOf("1 VERIFY"), "");
    BB_CHECK_EQUAL_STR(StackOf("7 0xff VERIFY"), "07");
    BB_CHECK(ErrorOf("0 VERIFY") == SCRIPT_ERR_VERIFY);
    BB_CHECK(ErrorOf("0x0000 VERIFY") == SCRIPT_ERR_VERIFY);
    BB_CHECK(ErrorOf("VERIFY") == SCRIPT_ERR_STACK_UNDERFLOW);

    BB_CHECK(ErrorOf("RETURN") == SCRIPT_ERR_OP_RETURN);
    BB_CHECK(ErrorOf("1 RETURN") == SCRIPT_ERR_OP_RETURN);
    BB_CHECK(ErrorOf("1 RETURN 'data'") == SCRIPT_ERR_OP_RETURN);

    BB_CHECK_EQUAL_STR(StackOf("1 1 EQUAL"), "01");
    BB_CHECK_EQUAL_STR(StackOf("1 2 EQUAL"), ".");
    BB_CHECK_EQUAL_STR(StackOf("0 0 EQUAL"), "01");
    // Byte strings are compared, not numbers.
    BB_CHECK_EQUAL_STR(StackOf("0x01 0x0100 EQUAL"), ".");
    BB_CHECK_EQUAL_STR(StackOf("'abc' 0x616263 EQUAL"), "01");
    BB_CHECK(ErrorOf("1 EQUAL") == SCRIPT_ERR_STACK_UNDERFLOW);
    BB_CHECK(ErrorOf("EQUAL") == SCRIPT_ERR_STACK_UNDERFLOW);

    BB_CHECK_EQUAL_STR(StackOf("1 1 EQUALVERIFY"), "");
    BB_CHECK_EQUAL_STR(StackOf("9 'x' 'x' EQUALVERIFY"), "09");
    BB_CHECK(ErrorOf("1 2 EQUALVERIFY") == SCRIPT_ERR_EQUALVERIFY);
    BB_CHECK(ErrorOf("1 EQUALVERIFY") == SCRIPT_ERR_STACK_UNDERFLOW);
}

BB_TEST(script_interpreter_unassigned_opcodes) {
    CNullSignatureChecker checker;
    for (int op = OP_16 + 1; op < OPCODE_SPACE; op++) {
        if (IsOpDefined(op)) {
            continue;
        }
        // Executed: fails.
        CScript live;
        live.PushInt(1).PushOp(op);
        ScriptStack stack;
        int error = SCRIPT_OK;
        BB_CHECK(!EvalScript(stack, live, checker, &error));
        BB_CHECK(error == SCRIPT_ERR_BAD_OPCODE);

        // Skipped by a false conditional: harmless.
        CScript skipped;
        skipped.PushInt(0).PushOp(OP_IF).PushOp(op).PushOp(OP_ENDIF).PushInt(1);
        ScriptStack skippedStack;
        BB_CHECK(EvalScript(skippedStack, skipped, checker, &error));
        BB_CHECK(error == SCRIPT_OK);
        BB_CHECK(skippedStack.size() == 1);
    }
}

BB_TEST(script_interpreter_arithmetic_unary) {
    BB_CHECK(LeavesNumber("16 1ADD", 17));
    BB_CHECK(LeavesNumber("-1 1ADD", 0));
    BB_CHECK(LeavesNumber("0 1SUB", -1));
    BB_CHECK(LeavesNumber("17 1SUB", 16));
    BB_CHECK(LeavesNumber("5 NEGATE", -5));
    BB_CHECK(LeavesNumber("-7 NEGATE", 7));
    BB_CHECK(LeavesNumber("0 NEGATE", 0));
    BB_CHECK(LeavesNumber("-5 ABS", 5));
    BB_CHECK(LeavesNumber("5 ABS", 5));
    BB_CHECK(LeavesNumber("0 ABS", 0));
    BB_CHECK(LeavesNumber("0 NOT", 1));
    BB_CHECK(LeavesNumber("1 NOT", 0));
    BB_CHECK(LeavesNumber("5 NOT", 0));
    BB_CHECK(LeavesNumber("-1 NOT", 0));
    BB_CHECK(LeavesNumber("0 0NOTEQUAL", 0));
    BB_CHECK(LeavesNumber("5 0NOTEQUAL", 1));
    BB_CHECK(LeavesNumber("-5 0NOTEQUAL", 1));

    const char* ops[] = { "1ADD", "1SUB", "NEGATE", "ABS", "NOT", "0NOTEQUAL" };
    for (size_t i = 0; i < sizeof(ops) / sizeof(ops[0]); i++) {
        BB_CHECK(ErrorOf(ops[i]) == SCRIPT_ERR_STACK_UNDERFLOW);
        std::string tooLong = std::string("0x0000000001 ") + ops[i];
        BB_CHECK(ErrorOf(tooLong.c_str()) == SCRIPT_ERR_NUMBER);
    }
}

BB_TEST(script_interpreter_arithmetic_binary) {
    BB_CHECK(LeavesNumber("2 3 ADD", 5));
    BB_CHECK(LeavesNumber("-1 1 ADD", 0));
    BB_CHECK(LeavesNumber("1000 2000 ADD", 3000));
    BB_CHECK(LeavesNumber("5 3 SUB", 2));
    BB_CHECK(LeavesNumber("3 5 SUB", -2));
    BB_CHECK(LeavesNumber("-3 -5 SUB", 2));

    BB_CHECK(LeavesNumber("1 1 BOOLAND", 1));
    BB_CHECK(LeavesNumber("1 0 BOOLAND", 0));
    BB_CHECK(LeavesNumber("0 1 BOOLAND", 0));
    BB_CHECK(LeavesNumber("0 0 BOOLAND", 0));
    BB_CHECK(LeavesNumber("-3 7 BOOLAND", 1));
    BB_CHECK(LeavesNumber("0 0 BOOLOR", 0));
    BB_CHECK(LeavesNumber("0 5 BOOLOR", 1));
    BB_CHECK(LeavesNumber("5 0 BOOLOR", 1));

    BB_CHECK(LeavesNumber("7 7 NUMEQUAL", 1));
    BB_CHECK(LeavesNumber("7 8 NUMEQUAL", 0));
    BB_CHECK(LeavesNumber("7 7 NUMNOTEQUAL", 0));
    BB_CHECK(LeavesNumber("7 8 NUMNOTEQUAL", 1));

    BB_CHECK(LeavesNumber("1 2 LESSTHAN", 1));
    BB_CHECK(LeavesNumber("2 1 LESSTHAN", 0));
    BB_CHECK(LeavesNumber("2 2 LESSTHAN", 0));
    BB_CHECK(LeavesNumber("-2 1 LESSTHAN", 1));
    BB_CHECK(LeavesNumber("2 1 GREATERTHAN", 1));
    BB_CHECK(LeavesNumber("1 2 GREATERTHAN", 0));
    BB_CHECK(LeavesNumber("2 2 GREATERTHAN", 0));
    BB_CHECK(LeavesNumber("2 2 LESSTHANOREQUAL", 1));
    BB_CHECK(LeavesNumber("1 2 LESSTHANOREQUAL", 1));
    BB_CHECK(LeavesNumber("3 2 LESSTHANOREQUAL", 0));
    BB_CHECK(LeavesNumber("2 2 GREATERTHANOREQUAL", 1));
    BB_CHECK(LeavesNumber("3 2 GREATERTHANOREQUAL", 1));
    BB_CHECK(LeavesNumber("1 2 GREATERTHANOREQUAL", 0));

    BB_CHECK(LeavesNumber("3 5 MIN", 3));
    BB_CHECK(LeavesNumber("5 3 MIN", 3));
    BB_CHECK(LeavesNumber("-3 5 MIN", -3));
    BB_CHECK(LeavesNumber("3 5 MAX", 5));
    BB_CHECK(LeavesNumber("5 3 MAX", 5));
    BB_CHECK(LeavesNumber("-3 -5 MAX", -3));

    const char* ops[] = { "ADD", "SUB", "BOOLAND", "BOOLOR", "NUMEQUAL",
                          "NUMEQUALVERIFY", "NUMNOTEQUAL", "LESSTHAN", "GREATERTHAN",
                          "LESSTHANOREQUAL", "GREATERTHANOREQUAL", "MIN", "MAX" };
    for (size_t i = 0; i < sizeof(ops) / sizeof(ops[0]); i++) {
        BB_CHECK(ErrorOf(ops[i]) == SCRIPT_ERR_STACK_UNDERFLOW);
        std::string oneOperand = std::string("1 ") + ops[i];
        BB_CHECK(ErrorOf(oneOperand.c_str()) == SCRIPT_ERR_STACK_UNDERFLOW);
        // A malformed number is refused in either operand position.
        std::string badFirst = std::string("0x0000000001 1 ") + ops[i];
        BB_CHECK(ErrorOf(badFirst.c_str()) == SCRIPT_ERR_NUMBER);
        std::string badSecond = std::string("1 0x0000000001 ") + ops[i];
        BB_CHECK(ErrorOf(badSecond.c_str()) == SCRIPT_ERR_NUMBER);
    }
}

BB_TEST(script_interpreter_arithmetic_within_and_verify) {
    // x min max: min is inside the range, max is outside.
    BB_CHECK(LeavesNumber("5 5 10 WITHIN", 1));
    BB_CHECK(LeavesNumber("9 5 10 WITHIN", 1));
    BB_CHECK(LeavesNumber("10 5 10 WITHIN", 0));
    BB_CHECK(LeavesNumber("4 5 10 WITHIN", 0));
    BB_CHECK(LeavesNumber("-1 -1 0 WITHIN", 1));
    BB_CHECK(LeavesNumber("0 -1 0 WITHIN", 0));
    BB_CHECK(LeavesNumber("5 5 5 WITHIN", 0));
    BB_CHECK(ErrorOf("1 2 WITHIN") == SCRIPT_ERR_STACK_UNDERFLOW);
    BB_CHECK(ErrorOf("WITHIN") == SCRIPT_ERR_STACK_UNDERFLOW);
    BB_CHECK(ErrorOf("0x0000000001 1 2 WITHIN") == SCRIPT_ERR_NUMBER);
    BB_CHECK(ErrorOf("1 0x0000000001 2 WITHIN") == SCRIPT_ERR_NUMBER);
    BB_CHECK(ErrorOf("1 2 0x0000000001 WITHIN") == SCRIPT_ERR_NUMBER);

    BB_CHECK_EQUAL_STR(StackOf("5 5 NUMEQUALVERIFY"), "");
    BB_CHECK_EQUAL_STR(StackOf("9 5 5 NUMEQUALVERIFY"), "09");
    BB_CHECK(ErrorOf("5 6 NUMEQUALVERIFY") == SCRIPT_ERR_NUMEQUALVERIFY);
}

BB_TEST(script_interpreter_number_encoding_rules) {
    // Four bytes is the longest operand; results may grow past that but
    // cannot be fed back into arithmetic.
    BB_CHECK(LeavesNumber("2147483647 1SUB", 2147483646LL));
    BB_CHECK(LeavesNumber("-2147483647 1ADD", -2147483646LL));
    BB_CHECK(LeavesNumber("2147483647 1ADD", 2147483648LL));
    BB_CHECK_EQUAL_STR(StackOf("2147483647 1ADD"), "0000008000");
    BB_CHECK(ErrorOf("2147483647 1ADD 1ADD") == SCRIPT_ERR_NUMBER);
    BB_CHECK(LeavesNumber("2147483647 2147483647 ADD", 4294967294LL));
    BB_CHECK(ErrorOf("2147483648 1ADD") == SCRIPT_ERR_NUMBER);

    // Only the shortest encoding of a value is a number.
    BB_CHECK(ErrorOf("0x0100 1ADD") == SCRIPT_ERR_NUMBER);
    BB_CHECK(ErrorOf("0x00 1ADD") == SCRIPT_ERR_NUMBER);
    BB_CHECK(ErrorOf("0x80 NOT") == SCRIPT_ERR_NUMBER);

    // Results are written in the shortest form.
    BB_CHECK_EQUAL_STR(StackOf("1 1 SUB"), ".");
    BB_CHECK_EQUAL_STR(StackOf("0 1SUB"), "81");
    BB_CHECK_EQUAL_STR(StackOf("127 1ADD"), "8000");
    BB_CHECK_EQUAL_STR(StackOf("-127 1SUB"), "8080");
    BB_CHECK_EQUAL_STR(StackOf("255 1ADD"), "0001");

    // A one-byte push and a constant are the same number.
    BB_CHECK(LeavesNumber("0x05 5 NUMEQUAL", 1));
}

BB_TEST(script_interpreter_hash_ops_known_vectors) {
    BB_CHECK_EQUAL_STR(StackOf("'abc' SHA256"),
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    BB_CHECK_EQUAL_STR(StackOf("0 SHA256"),
        "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    BB_CHECK_EQUAL_STR(StackOf("'abc' RIPEMD160"),
        "8eb208f7e05d987a9b044a8e98c6b087f15a0bfc");
    BB_CHECK_EQUAL_STR(StackOf("0 RIPEMD160"),
        "9c1185a5c5e9fc54612808977ee8f548b2258d31");
    BB_CHECK_EQUAL_STR(StackOf("'abc' HASH160"),
        "bb1be98c142444d7a56aa3981c3942a978e4dc33");
    BB_CHECK_EQUAL_STR(StackOf("'abc' HASH256"),
        "4f8b42c22dd3729b519ba6f68d2da7cc5b2d606d05daed5ad5128cc03e6c6358");

    // The composite operations equal their two steps.
    BB_CHECK_EQUAL_STR(StackOf("'abc' SHA256 RIPEMD160"), StackOf("'abc' HASH160"));
    BB_CHECK_EQUAL_STR(StackOf("'abc' SHA256 SHA256"), StackOf("'abc' HASH256"));

    BB_CHECK(ErrorOf("SHA256") == SCRIPT_ERR_STACK_UNDERFLOW);
    BB_CHECK(ErrorOf("RIPEMD160") == SCRIPT_ERR_STACK_UNDERFLOW);
    BB_CHECK(ErrorOf("HASH160") == SCRIPT_ERR_STACK_UNDERFLOW);
    BB_CHECK(ErrorOf("HASH256") == SCRIPT_ERR_STACK_UNDERFLOW);
}

BB_TEST(script_interpreter_hash_ops_match_crypto) {
    ByteVec message = Text("the quick brown fox");
    unsigned char sha[SHA256_OUTPUT_SIZE];
    unsigned char ripe[RIPEMD160_OUTPUT_SIZE];
    Sha256(&message[0], message.size(), sha);
    Ripemd160(&message[0], message.size(), ripe);
    uint160 h160 = Hash160(message);
    uint256 h256 = Hash256(message);

    BB_CHECK_EQUAL_STR(StackOf("'the quick brown fox' SHA256"),
                       HexEncode(sha, SHA256_OUTPUT_SIZE));
    BB_CHECK_EQUAL_STR(StackOf("'the quick brown fox' RIPEMD160"),
                       HexEncode(ripe, RIPEMD160_OUTPUT_SIZE));
    BB_CHECK_EQUAL_STR(StackOf("'the quick brown fox' HASH160"),
                       HexEncode(h160.begin(), h160.size()));
    BB_CHECK_EQUAL_STR(StackOf("'the quick brown fox' HASH256"),
                       HexEncode(h256.begin(), h256.size()));

    // The input is consumed and only the digest remains.
    BB_CHECK_EQUAL_STR(StackOf("7 'x' SHA256 SIZE NIP"), "07 20");
    BB_CHECK_EQUAL_STR(StackOf("7 'x' HASH256 SIZE NIP"), "07 20");
    BB_CHECK_EQUAL_STR(StackOf("7 'x' RIPEMD160 SIZE NIP"), "07 14");
    BB_CHECK_EQUAL_STR(StackOf("7 'x' HASH160 SIZE NIP"), "07 14");
}

BB_TEST(script_interpreter_cast_to_bool) {
    ByteVec value;
    BB_CHECK(!CastToBool(value));
    value.push_back(0x00);
    BB_CHECK(!CastToBool(value));
    value.push_back(0x00);
    BB_CHECK(!CastToBool(value));
    // Negative zero of any length.
    value[1] = 0x80;
    BB_CHECK(!CastToBool(value));
    value.resize(1);
    value[0] = 0x80;
    BB_CHECK(!CastToBool(value));

    value[0] = 0x01;
    BB_CHECK(CastToBool(value));
    value[0] = 0x81;
    BB_CHECK(CastToBool(value));
    // The sign bit pattern anywhere but in the last byte is a value bit.
    value[0] = 0x80;
    value.push_back(0x00);
    BB_CHECK(CastToBool(value));
    value[1] = 0x80;
    BB_CHECK(CastToBool(value));
    value[0] = 0x00;
    value[1] = 0x01;
    BB_CHECK(CastToBool(value));
}

BB_TEST(script_interpreter_eval_preloaded_stack) {
    CNullSignatureChecker checker;
    ScriptStack stack;
    stack.push_back(CScriptNum(2).GetBytes());
    stack.push_back(CScriptNum(3).GetBytes());
    CScript script;
    script.PushOp(OP_ADD);
    // A null error pointer is allowed.
    BB_CHECK(EvalScript(stack, script, checker, NULL));
    BB_CHECK(stack.size() == 1);
    BB_CHECK(stack[0] == CScriptNum(5).GetBytes());

    // A failing script reports through the return value alone, too.
    BB_CHECK(!EvalScript(stack, script, checker, NULL));

    // A stale error value is overwritten on success.
    int error = SCRIPT_ERR_VERIFY;
    BB_CHECK(EvalScript(stack, CScript(), checker, &error));
    BB_CHECK(error == SCRIPT_OK);
}

BB_TEST(script_interpreter_verify_script) {
    CNullSignatureChecker checker;
    int error = SCRIPT_ERR_COUNT;
    CScript one;
    one.PushInt(1);
    CScript two;
    two.PushInt(2);
    CScript equalsOne;
    equalsOne.PushInt(1).PushOp(OP_EQUAL);

    BB_CHECK(VerifyScript(one, equalsOne, checker, &error));
    BB_CHECK(error == SCRIPT_OK);
    BB_CHECK(VerifyScript(one, equalsOne, checker, NULL));

    BB_CHECK(!VerifyScript(two, equalsOne, checker, &error));
    BB_CHECK(error == SCRIPT_ERR_EVAL_FALSE);
    BB_CHECK(!VerifyScript(two, equalsOne, checker, NULL));

    // Nothing left on the stack is as good as false.
    BB_CHECK(!VerifyScript(CScript(), CScript(), checker, &error));
    BB_CHECK(error == SCRIPT_ERR_EVAL_FALSE);

    // The output script sees the stack the input script built.
    CScript pair;
    pair.PushInt(20).PushInt(22);
    CScript sumIs42;
    sumIs42.PushOp(OP_ADD).PushInt(42).PushOp(OP_NUMEQUAL);
    BB_CHECK(VerifyScript(pair, sumIs42, checker, &error));
    BB_CHECK(error == SCRIPT_OK);

    // Only the top element decides.
    CScript falseUnderTrue;
    falseUnderTrue.PushInt(0).PushInt(1);
    BB_CHECK(VerifyScript(falseUnderTrue, CScript(), checker, &error));
    CScript trueUnderFalse;
    trueUnderFalse.PushInt(1).PushInt(0);
    BB_CHECK(!VerifyScript(trueUnderFalse, CScript(), checker, &error));
    BB_CHECK(error == SCRIPT_ERR_EVAL_FALSE);
}

BB_TEST(script_interpreter_verify_script_failures) {
    CNullSignatureChecker checker;
    int error = SCRIPT_OK;
    CScript one;
    one.PushInt(1);

    // Any operation in the input script is refused before anything runs.
    CScript withOp;
    withOp.PushInt(1).PushOp(OP_DUP);
    BB_CHECK(!VerifyScript(withOp, CScript(), checker, &error));
    BB_CHECK(error == SCRIPT_ERR_SIG_PUSHONLY);
    CScript withNop;
    withNop.PushInt(1).PushOp(OP_NOP);
    BB_CHECK(!VerifyScript(withNop, one, checker, &error));
    BB_CHECK(error == SCRIPT_ERR_SIG_PUSHONLY);

    // A truncated input script is not push-only either.
    ByteVec cut;
    cut.push_back(0x05);
    cut.push_back(0x01);
    BB_CHECK(!VerifyScript(CScript(cut), one, checker, &error));
    BB_CHECK(error == SCRIPT_ERR_SIG_PUSHONLY);

    // Failures of the output script keep their own code.
    CScript dup;
    dup.PushOp(OP_DUP);
    BB_CHECK(!VerifyScript(CScript(), dup, checker, &error));
    BB_CHECK(error == SCRIPT_ERR_STACK_UNDERFLOW);
    CScript ret;
    ret.PushOp(OP_RETURN);
    BB_CHECK(!VerifyScript(one, ret, checker, &error));
    BB_CHECK(error == SCRIPT_ERR_OP_RETURN);

    // Failures of the input script as well: an oversized element.
    CScript bigPush;
    bigPush.PushData(ByteVec(600, 0x01));
    BB_CHECK(!VerifyScript(bigPush, one, checker, &error));
    BB_CHECK(error == SCRIPT_ERR_PUSH_SIZE);

    // The alternate stack does not survive from one script to the next.
    CScript fromAlt;
    fromAlt.PushInt(1).PushOp(OP_TOALT).PushOp(OP_FROMALT);
    BB_CHECK(VerifyScript(CScript(), fromAlt, checker, &error));
    CScript onlyFromAlt;
    onlyFromAlt.PushOp(OP_FROMALT);
    BB_CHECK(!VerifyScript(one, onlyFromAlt, checker, &error));
    BB_CHECK(error == SCRIPT_ERR_ALTSTACK_UNDERFLOW);
}

BB_TEST(script_interpreter_error_strings) {
    std::string unknown = ScriptErrorString(SCRIPT_ERR_COUNT);
    BB_CHECK(!unknown.empty());
    BB_CHECK_EQUAL_STR(std::string(ScriptErrorString(-1)), unknown);
    BB_CHECK_EQUAL_STR(std::string(ScriptErrorString(SCRIPT_ERR_COUNT + 100)), unknown);
    for (int code = 0; code < SCRIPT_ERR_COUNT; code++) {
        BB_CHECK(ScriptErrorString(code) != NULL);
        std::string text = ScriptErrorString(code);
        BB_CHECK(!text.empty());
        BB_CHECK(text != unknown);
        // Every code has its own wording.
        for (int other = 0; other < code; other++) {
            BB_CHECK(text != std::string(ScriptErrorString(other)));
        }
    }
}
// fix checkqueue batching
// inline coinbase split
