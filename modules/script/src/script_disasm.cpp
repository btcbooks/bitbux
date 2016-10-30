#include "script_disasm.h"

#include "encoding_hex.h"
#include "script_opcodes.h"

const char* const SCRIPT_DISASM_ERROR = "[error]";

namespace {

const char* const HEX_PREFIX = "0x";
const char* const EMPTY_PUSH_TEXT = "''";
const char TOKEN_SEPARATOR = ' ';

}

std::string DisassembleScript(const CScript& script) {
    std::string text;
    size_t pos = 0;
    int opcode = OP_INVALID;
    ByteVec data;
    while (pos < script.Size()) {
        if (!text.empty()) {
            text += TOKEN_SEPARATOR;
        }
        if (!script.GetOp(pos, opcode, data)) {
            text += SCRIPT_DISASM_ERROR;
            break;
        }
        if (opcode > OP_PUSHLEN4 || opcode == OP_FALSE) {
            text += GetOpName(opcode);
        } else if (data.empty()) {
            text += EMPTY_PUSH_TEXT;
        } else {
            text += HEX_PREFIX;
            text += HexEncode(data);
        }
    }
    return text;
}
// inline coinbase split
// trim checkpoint table on 32-bit builds
// trim checkqueue batching under load
// rework script interpreter stack
// clean up bloom filter sizing
