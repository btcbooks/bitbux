#include "script_opcodes.h"

#include <string.h>

namespace {

struct COpName {
    int m_opcode;
    const char* m_name;
};

const char* const OP_NAME_UNKNOWN = "OP_UNKNOWN";
const char* const OP_NAME_DIRECT_PUSH = "OP_PUSHDATA";
const int OP_BYTE_MAX = 0xff;

// One entry per assigned operation, in numeric order. The mnemonic of an
// operation is the name printed by the disassembler and accepted by the
// parser.
const COpName OP_NAMES[] = {
    { OP_FALSE, "OP_FALSE" },
    { OP_PUSHLEN1, "OP_PUSHLEN1" },
    { OP_PUSHLEN2, "OP_PUSHLEN2" },
    { OP_PUSHLEN4, "OP_PUSHLEN4" },
    { OP_NEG1, "OP_NEG1" },
    { OP_1, "OP_1" },
    { OP_2, "OP_2" },
    { OP_3, "OP_3" },
    { OP_4, "OP_4" },
    { OP_5, "OP_5" },
    { OP_6, "OP_6" },
    { OP_7, "OP_7" },
    { OP_8, "OP_8" },
    { OP_9, "OP_9" },
    { OP_10, "OP_10" },
    { OP_11, "OP_11" },
    { OP_12, "OP_12" },
    { OP_13, "OP_13" },
    { OP_14, "OP_14" },
    { OP_15, "OP_15" },
    { OP_16, "OP_16" },
    { OP_NOP, "OP_NOP" },
    { OP_IF, "OP_IF" },
    { OP_NOTIF, "OP_NOTIF" },
    { OP_ELSE, "OP_ELSE" },
    { OP_ENDIF, "OP_ENDIF" },
    { OP_VERIFY, "OP_VERIFY" },
    { OP_RETURN, "OP_RETURN" },
    { OP_DUP, "OP_DUP" },
    { OP_DROP, "OP_DROP" },
    { OP_SWAP, "OP_SWAP" },
    { OP_OVER, "OP_OVER" },
    { OP_ROT, "OP_ROT" },
    { OP_PICK, "OP_PICK" },
    { OP_ROLL, "OP_ROLL" },
    { OP_DEPTH, "OP_DEPTH" },
    { OP_SIZE, "OP_SIZE" },
    { OP_NIP, "OP_NIP" },
    { OP_TUCK, "OP_TUCK" },
    { OP_2DUP, "OP_2DUP" },
    { OP_2DROP, "OP_2DROP" },
    { OP_TOALT, "OP_TOALT" },
    { OP_FROMALT, "OP_FROMALT" },
    { OP_IFDUP, "OP_IFDUP" },
    { OP_EQUAL, "OP_EQUAL" },
    { OP_EQUALVERIFY, "OP_EQUALVERIFY" },
    { OP_ADD, "OP_ADD" },
    { OP_SUB, "OP_SUB" },
    { OP_NEGATE, "OP_NEGATE" },
    { OP_ABS, "OP_ABS" },
    { OP_NOT, "OP_NOT" },
    { OP_0NOTEQUAL, "OP_0NOTEQUAL" },
    { OP_1ADD, "OP_1ADD" },
    { OP_1SUB, "OP_1SUB" },
    { OP_BOOLAND, "OP_BOOLAND" },
    { OP_BOOLOR, "OP_BOOLOR" },
    { OP_NUMEQUAL, "OP_NUMEQUAL" },
    { OP_NUMEQUALVERIFY, "OP_NUMEQUALVERIFY" },
    { OP_NUMNOTEQUAL, "OP_NUMNOTEQUAL" },
    { OP_LESSTHAN, "OP_LESSTHAN" },
    { OP_GREATERTHAN, "OP_GREATERTHAN" },
    { OP_LESSTHANOREQUAL, "OP_LESSTHANOREQUAL" },
    { OP_GREATERTHANOREQUAL, "OP_GREATERTHANOREQUAL" },
    { OP_MIN, "OP_MIN" },
    { OP_MAX, "OP_MAX" },
    { OP_WITHIN, "OP_WITHIN" },
    { OP_RIPEMD160, "OP_RIPEMD160" },
    { OP_SHA256, "OP_SHA256" },
    { OP_HASH160, "OP_HASH160" },
    { OP_HASH256, "OP_HASH256" },
    { OP_CHECKSIG, "OP_CHECKSIG" },
    { OP_CHECKSIGVERIFY, "OP_CHECKSIGVERIFY" },
    { OP_CHECKMULTISIG, "OP_CHECKMULTISIG" },
    { OP_CHECKMULTISIGVERIFY, "OP_CHECKMULTISIGVERIFY" },
    { OP_CODESEPARATOR, "OP_CODESEPARATOR" }
};

// Second spellings accepted by the reverse lookup only.
const COpName OP_ALIASES[] = {
    { OP_FALSE, "OP_0" },
    { OP_TRUE, "OP_TRUE" }
};

const size_t OP_NAME_COUNT = sizeof(OP_NAMES) / sizeof(OP_NAMES[0]);
const size_t OP_ALIAS_COUNT = sizeof(OP_ALIASES) / sizeof(OP_ALIASES[0]);

// Entry of the name table for an opcode, or NULL when it has none.
const COpName* FindOp(int opcode) {
    for (size_t i = 0; i < OP_NAME_COUNT; i++) {
        if (OP_NAMES[i].m_opcode == opcode) {
            return &OP_NAMES[i];
        }
    }
    return NULL;
}

bool IsDirectPush(int opcode) {
    return opcode > OP_FALSE && opcode <= OP_PUSH_MAX_DIRECT;
}

}

const char* GetOpName(int opcode) {
    if (opcode < 0 || opcode > OP_BYTE_MAX) {
        return OP_NAME_UNKNOWN;
    }
    if (IsDirectPush(opcode)) {
        return OP_NAME_DIRECT_PUSH;
    }
    const COpName* entry = FindOp(opcode);
    if (entry == NULL) {
        return OP_NAME_UNKNOWN;
    }
    return entry->m_name;
}

int GetOpByName(const char* name) {
    if (name == NULL) {
        return OP_INVALID;
    }
    for (size_t i = 0; i < OP_NAME_COUNT; i++) {
        if (strcmp(OP_NAMES[i].m_name, name) == 0) {
            return OP_NAMES[i].m_opcode;
        }
    }
    for (size_t j = 0; j < OP_ALIAS_COUNT; j++) {
        if (strcmp(OP_ALIASES[j].m_name, name) == 0) {
            return OP_ALIASES[j].m_opcode;
        }
    }
    return OP_INVALID;
}

bool IsOpDefined(int opcode) {
    if (opcode < 0 || opcode > OP_BYTE_MAX) {
        return false;
    }
    return IsDirectPush(opcode) || FindOp(opcode) != NULL;
}
// drop version message parse
// optimize block index lookup
// document signal handlers
// inline addr relay in the RPC path
// fix checkqueue batching on 32-bit builds
// rename wallet key encryption
// trim addr relay on shutdown
