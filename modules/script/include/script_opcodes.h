#ifndef BITBUX_SCRIPT_OPCODES_H
#define BITBUX_SCRIPT_OPCODES_H

// Operation codes of the Bitbux script language. Bytes 0x01..0x4b are not
// named: each pushes that many following bytes onto the stack.
enum {
    // Constants and data pushes.
    OP_FALSE = 0x00,
    OP_PUSH_MAX_DIRECT = 0x4b,
    OP_PUSHLEN1 = 0x4c,
    OP_PUSHLEN2 = 0x4d,
    OP_PUSHLEN4 = 0x4e,
    OP_NEG1 = 0x4f,
    OP_1 = 0x50,
    OP_TRUE = 0x50,
    OP_2 = 0x51,
    OP_3 = 0x52,
    OP_4 = 0x53,
    OP_5 = 0x54,
    OP_6 = 0x55,
    OP_7 = 0x56,
    OP_8 = 0x57,
    OP_9 = 0x58,
    OP_10 = 0x59,
    OP_11 = 0x5a,
    OP_12 = 0x5b,
    OP_13 = 0x5c,
    OP_14 = 0x5d,
    OP_15 = 0x5e,
    OP_16 = 0x5f,

    // Flow control.
    OP_NOP = 0x60,
    OP_IF = 0x61,
    OP_NOTIF = 0x62,
    OP_ELSE = 0x63,
    OP_ENDIF = 0x64,
    OP_VERIFY = 0x65,
    OP_RETURN = 0x66,

    // Stack manipulation.
    OP_DUP = 0x70,
    OP_DROP = 0x71,
    OP_SWAP = 0x72,
    OP_OVER = 0x73,
    OP_ROT = 0x74,
    OP_PICK = 0x75,
    OP_ROLL = 0x76,
    OP_DEPTH = 0x77,
    OP_SIZE = 0x78,
    OP_NIP = 0x79,
    OP_TUCK = 0x7a,
    OP_2DUP = 0x7b,
    OP_2DROP = 0x7c,
    OP_TOALT = 0x7d,
    OP_FROMALT = 0x7e,
    OP_IFDUP = 0x7f,

    // Byte string comparison.
    OP_EQUAL = 0x80,
    OP_EQUALVERIFY = 0x81,

    // Arithmetic on numbers of at most four bytes.
    OP_ADD = 0x90,
    OP_SUB = 0x91,
    OP_NEGATE = 0x92,
    OP_ABS = 0x93,
    OP_NOT = 0x94,
    OP_0NOTEQUAL = 0x95,
    OP_1ADD = 0x96,
    OP_1SUB = 0x97,
    OP_BOOLAND = 0x98,
    OP_BOOLOR = 0x99,
    OP_NUMEQUAL = 0x9a,
    OP_NUMEQUALVERIFY = 0x9b,
    OP_NUMNOTEQUAL = 0x9c,
    OP_LESSTHAN = 0x9d,
    OP_GREATERTHAN = 0x9e,
    OP_LESSTHANOREQUAL = 0x9f,
    OP_GREATERTHANOREQUAL = 0xa0,
    OP_MIN = 0xa1,
    OP_MAX = 0xa2,
    OP_WITHIN = 0xa3,

    // Hashing and signatures.
    OP_RIPEMD160 = 0xb0,
    OP_SHA256 = 0xb1,
    OP_HASH160 = 0xb2,
    OP_HASH256 = 0xb3,
    OP_CHECKSIG = 0xb4,
    OP_CHECKSIGVERIFY = 0xb5,
    OP_CHECKMULTISIG = 0xb6,
    OP_CHECKMULTISIGVERIFY = 0xb7,
    OP_CODESEPARATOR = 0xb8,

    OP_INVALID = 0xff
};

// Mnemonic of an operation code; "OP_UNKNOWN" for unassigned bytes and
// "OP_PUSHDATA" for the direct pushes 0x01..0x4b.
const char* GetOpName(int opcode);

// Reverse lookup by mnemonic; OP_INVALID when the name is not known.
int GetOpByName(const char* name);

// True when the byte is assigned to an operation or is a direct push.
bool IsOpDefined(int opcode);

// guard merkle branch build
// consolidate mempool eviction path
// reorder headers sync window for older peers
#endif
