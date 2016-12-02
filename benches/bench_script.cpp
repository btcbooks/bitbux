#include <stdio.h>

#include <vector>

#include "common.h"
#include "script_interpreter.h"
#include "script_opcodes.h"
#include "script_script.h"

namespace {

const unsigned long DEFAULT_ITERATIONS = 20000;

} // namespace

int main(int argc, char** argv) {
    unsigned long iterations = BenchIterations(argc, argv, DEFAULT_ITERATIONS);
    // Arithmetic and stack work without signatures: ((2 + 3) dup *)-style
    // steps repeated, ending with a comparison.
    CScript script;
    script.PushInt(1);
    for (int n = 0; n < 50; ++n) {
        script.PushInt(3).PushOp(OP_ADD).PushOp(OP_DUP).PushOp(OP_DROP);
    }
    script.PushInt(151).PushOp(OP_NUMEQUAL);
    CNullSignatureChecker checker;
    double start = BenchNow();
    for (unsigned long i = 0; i < iterations; ++i) {
        ScriptStack stack;
        int error = SCRIPT_OK;
        if (!EvalScript(stack, script, checker, &error) || stack.empty()) {
            fprintf(stderr, "script failed: %s\n", ScriptErrorString(error));
            return 1;
        }
    }
    double elapsed = BenchNow() - start;
    BenchReport("script_eval_200_ops", iterations, elapsed, 0);
    return 0;
}
// refactor checkpoint table
// tidy script cache
