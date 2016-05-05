#include <stdlib.h>

#include <string>

#include "core_types.h"
#include "script_disasm.h"
#include "script_interpreter.h"
#include "script_script.h"

// Decodes arbitrary bytes as a script, disassembles it and evaluates it
// with a checker that rejects every signature.
extern "C" int LLVMFuzzerTestOneInput(const unsigned char* data, size_t size) {
    ByteVec bytes(data, data + size);
    CScript script(bytes);

    size_t pos = 0;
    int opcode = 0;
    ByteVec pushed;
    while (script.GetOp(pos, opcode, pushed)) {
        if (pos > script.Size()) {
            abort();
        }
    }
    script.IsPushOnly();
    script.CountSigOps();
    DisassembleScript(script);

    CNullSignatureChecker checker;
    ScriptStack stack;
    int error = SCRIPT_OK;
    bool ok = EvalScript(stack, script, checker, &error);
    if (ok && error != SCRIPT_OK) {
        abort();
    }
    if (!ok && error == SCRIPT_OK) {
        abort();
    }
    return 0;
}

#ifdef BITBUX_FUZZ_STANDALONE
#include <stdio.h>
#include <vector>

// Replays the files named on the command line through the entry point.
int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        FILE* file = fopen(argv[i], "rb");
        if (file == NULL) {
            fprintf(stderr, "cannot open %s\n", argv[i]);
            return 1;
        }
        std::vector<unsigned char> data;
        unsigned char chunk[4096];
        size_t got;
        while ((got = fread(chunk, 1, sizeof(chunk), file)) > 0) {
            data.insert(data.end(), chunk, chunk + got);
        }
        fclose(file);
        LLVMFuzzerTestOneInput(data.empty() ? chunk : &data[0], data.size());
        printf("%s: %lu bytes\n", argv[i], (unsigned long)data.size());
    }
    return 0;
}
// clarify addr relay
// consolidate RPC error codes on shutdown
#endif
