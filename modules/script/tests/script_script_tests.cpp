#include "harness.h"

#include <string>

#include "core_data_stream.h"
#include "core_limits.h"
#include "core_script_number.h"
#include "core_serialize.h"
#include "encoding_hex.h"
#include "script_opcodes.h"
#include "script_script.h"

namespace {

const unsigned char FILL_BYTE = 0xab;

// Number of assigned bytes: 75 direct pushes plus the named operations.
const int DEFINED_OPCODE_COUNT = 150;
const int OPCODE_SPACE = 256;

ByteVec Filled(size_t len, unsigned char value) {
    return ByteVec(len, value);
}

ByteVec FromHex(const std::string& hex) {
    ByteVec out;
    if (!hex.empty()) {
        BB_CHECK(HexDecode(hex, out));
    }
    return out;
}

// Size of the opcode plus length field the builder must choose for a push.
size_t ExpectedPushHeader(size_t len) {
    if (len <= 75) {
        return 1;
    }
    if (len <= 255) {
        return 2;
    }
    if (len <= 65535) {
        return 3;
    }
    return 5;
}

int ExpectedPushOpcode(size_t len) {
    if (len <= 75) {
        return (int)len;
    }
    if (len <= 255) {
        return OP_PUSHLEN1;
    }
    if (len <= 65535) {
        return OP_PUSHLEN2;
    }
    return OP_PUSHLEN4;
}

// Builds a push of len bytes and checks its encoding and its decoding.
void CheckPushRoundTrip(size_t len) {
    ByteVec payload = Filled(len, FILL_BYTE);
    CScript script;
    script.PushData(payload);
    size_t header = ExpectedPushHeader(len);
    BB_CHECK(script.Size() == header + len);
    BB_CHECK(script.Bytes()[0] == ExpectedPushOpcode(len));

    size_t pos = 0;
    int opcode = OP_INVALID;
    ByteVec data;
    BB_CHECK(script.GetOp(pos, opcode, data));
    BB_CHECK(opcode == ExpectedPushOpcode(len));
    BB_CHECK(data == payload);
    BB_CHECK(pos == script.Size());
    BB_CHECK(!script.GetOp(pos, opcode, data));
    BB_CHECK(data.empty());

    // The pointer overload must produce the same bytes.
    CScript viaPointer;
    if (len == 0) {
        viaPointer.PushData(NULL, 0);
    } else {
        viaPointer.PushData(&payload[0], payload.size());
    }
    BB_CHECK(viaPointer == script);

    // Without its last byte the push no longer fits, unless nothing is left.
    if (script.Size() > 1) {
        ByteVec cut(script.Bytes().begin(), script.Bytes().end() - 1);
        CScript truncated(cut);
        size_t cutPos = 0;
        BB_CHECK(!truncated.GetOp(cutPos, opcode, data));
        BB_CHECK(cutPos == 0);
        BB_CHECK(!truncated.IsPushOnly());
    }
}

}

BB_TEST(script_script_push_forms_boundaries) {
    CheckPushRoundTrip(0);
    CheckPushRoundTrip(1);
    CheckPushRoundTrip(75);
    CheckPushRoundTrip(76);
    CheckPushRoundTrip(255);
    CheckPushRoundTrip(256);
    CheckPushRoundTrip(65535);
    CheckPushRoundTrip(65536);
}

BB_TEST(script_script_push_length_fields) {
    // The length field is little-endian and as short as the form allows.
    CScript s76;
    s76.PushData(Filled(76, FILL_BYTE));
    BB_CHECK(s76.Bytes()[0] == 0x4c);
    BB_CHECK(s76.Bytes()[1] == 76);

    CScript s255;
    s255.PushData(Filled(255, FILL_BYTE));
    BB_CHECK(s255.Bytes()[0] == 0x4c);
    BB_CHECK(s255.Bytes()[1] == 0xff);

    CScript s256;
    s256.PushData(Filled(256, FILL_BYTE));
    BB_CHECK(s256.Bytes()[0] == 0x4d);
    BB_CHECK(s256.Bytes()[1] == 0x00);
    BB_CHECK(s256.Bytes()[2] == 0x01);

    CScript s65535;
    s65535.PushData(Filled(65535, FILL_BYTE));
    BB_CHECK(s65535.Bytes()[0] == 0x4d);
    BB_CHECK(s65535.Bytes()[1] == 0xff);
    BB_CHECK(s65535.Bytes()[2] == 0xff);

    CScript s65536;
    s65536.PushData(Filled(65536, FILL_BYTE));
    BB_CHECK(s65536.Bytes()[0] == 0x4e);
    BB_CHECK(s65536.Bytes()[1] == 0x00);
    BB_CHECK(s65536.Bytes()[2] == 0x00);
    BB_CHECK(s65536.Bytes()[3] == 0x01);
    BB_CHECK(s65536.Bytes()[4] == 0x00);

    CScript empty;
    empty.PushData(ByteVec());
    BB_CHECK(empty.Bytes() == FromHex("00"));
}

BB_TEST(script_script_getop_truncated) {
    const char* cases[] = {
        "0501",        // direct push of five bytes with one present
        "4c",          // length byte missing
        "4c0501",      // one-byte length, data short
        "4d01",        // two-byte length cut in half
        "4d0200ff",    // two-byte length, data short
        "4e010000",    // four-byte length cut
        "4e02000000ff" // four-byte length, data short
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        CScript script(FromHex(cases[i]));
        size_t pos = 0;
        int opcode = OP_DUP;
        ByteVec data(1, FILL_BYTE);
        BB_CHECK(!script.GetOp(pos, opcode, data));
        BB_CHECK(pos == 0);
        BB_CHECK(data.empty());
    }

    // A good operation in front is still decoded; the failure comes after.
    CScript script(FromHex("700501"));
    size_t pos = 0;
    int opcode = OP_INVALID;
    ByteVec data;
    BB_CHECK(script.GetOp(pos, opcode, data));
    BB_CHECK(opcode == OP_DUP);
    BB_CHECK(pos == 1);
    BB_CHECK(!script.GetOp(pos, opcode, data));
    BB_CHECK(pos == 1);
}

BB_TEST(script_script_getop_sequence) {
    CScript script;
    script.PushOp(OP_DUP).PushData(FromHex("010203")).PushOp(OP_FALSE).PushOp(OP_CHECKSIG);
    BB_CHECK(script.Bytes() == FromHex("700301020300b4"));

    size_t pos = 0;
    int opcode = OP_INVALID;
    ByteVec data;
    BB_CHECK(script.GetOp(pos, opcode, data));
    BB_CHECK(opcode == OP_DUP);
    BB_CHECK(data.empty());
    BB_CHECK(script.GetOp(pos, opcode, data));
    BB_CHECK(opcode == 3);
    BB_CHECK(data == FromHex("010203"));
    BB_CHECK(script.GetOp(pos, opcode, data));
    BB_CHECK(opcode == OP_FALSE);
    BB_CHECK(data.empty());
    BB_CHECK(script.GetOp(pos, opcode, data));
    BB_CHECK(opcode == OP_CHECKSIG);
    BB_CHECK(pos == script.Size());
    BB_CHECK(!script.GetOp(pos, opcode, data));

    // A position past the end is the end, not a crash.
    size_t far = script.Size() + 10;
    BB_CHECK(!script.GetOp(far, opcode, data));

    CScript none;
    size_t zero = 0;
    BB_CHECK(!none.GetOp(zero, opcode, data));
}

BB_TEST(script_script_push_int_forms) {
    BB_CHECK(CScript().PushInt(0).Bytes() == FromHex("00"));
    BB_CHECK(CScript().PushInt(-1).Bytes() == FromHex("4f"));
    BB_CHECK(CScript().PushInt(1).Bytes() == FromHex("50"));
    BB_CHECK(CScript().PushInt(16).Bytes() == FromHex("5f"));
    for (int v = 1; v <= 16; v++) {
        CScript script;
        script.PushInt(v);
        BB_CHECK(script.Size() == 1);
        BB_CHECK(script.Bytes()[0] == OP_1 + v - 1);
    }

    // Outside the constant range the number encoding is pushed as data.
    BB_CHECK(CScript().PushInt(17).Bytes() == FromHex("0111"));
    BB_CHECK(CScript().PushInt(-2).Bytes() == FromHex("0182"));
    BB_CHECK(CScript().PushInt(127).Bytes() == FromHex("017f"));
    BB_CHECK(CScript().PushInt(128).Bytes() == FromHex("028000"));
    BB_CHECK(CScript().PushInt(-128).Bytes() == FromHex("028080"));
    BB_CHECK(CScript().PushInt(255).Bytes() == FromHex("02ff00"));
    BB_CHECK(CScript().PushInt(256).Bytes() == FromHex("020001"));
    BB_CHECK(CScript().PushInt(32767).Bytes() == FromHex("02ff7f"));
    BB_CHECK(CScript().PushInt(32768).Bytes() == FromHex("03008000"));

    const int64 values[] = { 17, -2, -17, 1000, -1000, 65536, 2147483647LL,
                             -2147483647LL, 4294967296LL };
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
        CScript viaInt;
        viaInt.PushInt(values[i]);
        CScript viaData;
        viaData.PushData(CScriptNum(values[i]).GetBytes());
        BB_CHECK(viaInt == viaData);
        BB_CHECK(viaInt.IsPushOnly());
    }
}

BB_TEST(script_script_is_push_only) {
    BB_CHECK(CScript().IsPushOnly());
    CScript pushes;
    pushes.PushInt(0).PushInt(-1).PushInt(16).PushData(Filled(80, FILL_BYTE));
    pushes.PushData(Filled(300, FILL_BYTE));
    BB_CHECK(pushes.IsPushOnly());

    // OP_16 is the last push-like byte, OP_NOP the first that is not.
    BB_CHECK(CScript().PushOp(OP_16).IsPushOnly());
    BB_CHECK(!CScript().PushOp(OP_NOP).IsPushOnly());
    BB_CHECK(!CScript().PushInt(1).PushOp(OP_DUP).IsPushOnly());
    BB_CHECK(!CScript().PushOp(OP_CHECKSIG).IsPushOnly());

    // A push that runs off the end is not a push.
    BB_CHECK(!CScript(FromHex("500501")).IsPushOnly());
}

BB_TEST(script_script_count_sigops) {
    BB_CHECK(CScript().CountSigOps() == 0);
    BB_CHECK(CScript().PushOp(OP_CHECKSIG).CountSigOps() == 1);
    BB_CHECK(CScript().PushOp(OP_CHECKSIGVERIFY).CountSigOps() == 1);
    BB_CHECK(CScript().PushOp(OP_CHECKMULTISIG).CountSigOps() == MAX_MULTISIG_KEYS);
    BB_CHECK(CScript().PushOp(OP_CHECKMULTISIGVERIFY).CountSigOps() == MAX_MULTISIG_KEYS);

    CScript mixed;
    mixed.PushOp(OP_DUP).PushOp(OP_CHECKSIG).PushOp(OP_CHECKSIGVERIFY);
    mixed.PushOp(OP_CHECKMULTISIG).PushOp(OP_CHECKMULTISIGVERIFY).PushOp(OP_HASH160);
    BB_CHECK(mixed.CountSigOps() == 2 + 2 * MAX_MULTISIG_KEYS);

    // Bytes inside pushed data are data, whatever their value.
    ByteVec lookalike;
    lookalike.push_back((unsigned char)OP_CHECKSIG);
    lookalike.push_back((unsigned char)OP_CHECKMULTISIG);
    BB_CHECK(CScript().PushData(lookalike).CountSigOps() == 0);

    // Counting ends at a truncated push: b4, then a push of five bytes
    // that holds only one (which happens to be b4 again).
    BB_CHECK(CScript(FromHex("b405b4")).CountSigOps() == 1);
}

BB_TEST(script_script_append_clear_compare) {
    CScript a;
    a.PushOp(OP_DUP);
    CScript b;
    b.PushOp(OP_HASH160).PushInt(5);
    CScript joined(a);
    joined.Append(b);
    BB_CHECK(joined.Bytes() == FromHex("70b254"));
    BB_CHECK(joined.Size() == 3);

    // Appending a script to itself doubles it.
    joined.Append(joined);
    BB_CHECK(joined.Bytes() == FromHex("70b25470b254"));

    joined.Append(CScript());
    BB_CHECK(joined.Size() == 6);

    BB_CHECK(a == CScript(FromHex("70")));
    BB_CHECK(a != b);
    BB_CHECK(!(a == b));
    BB_CHECK(a < b);
    BB_CHECK(!(b < a));
    BB_CHECK(!(a < a));
    // A proper prefix sorts first.
    BB_CHECK(CScript() < a);
    BB_CHECK(a < joined);

    BB_CHECK(!joined.Empty());
    joined.Clear();
    BB_CHECK(joined.Empty());
    BB_CHECK(joined.Size() == 0);
    BB_CHECK(joined == CScript());

    // Only the low byte of an opcode value is stored.
    BB_CHECK(CScript().PushOp(OP_INVALID).Bytes() == FromHex("ff"));
}

BB_TEST(script_script_serialize_roundtrip) {
    CScript script;
    script.PushOp(OP_DUP).PushData(FromHex("0102030405")).PushOp(OP_CHECKSIG);
    CDataStream s;
    s << script;
    // One count byte, then the script bytes verbatim.
    BB_CHECK(s.Size() == script.Size() + 1);
    BB_CHECK(s.Data()[0] == script.Size());
    CScript back;
    s >> back;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(back == script);

    CDataStream emptyStream;
    emptyStream << CScript();
    BB_CHECK(emptyStream.Size() == 1);
    CScript emptyBack;
    emptyBack.PushOp(OP_NOP);
    emptyStream >> emptyBack;
    BB_CHECK(emptyStream.Good());
    BB_CHECK(emptyBack.Empty());
}

BB_TEST(script_script_serialize_limits) {
    // Exactly the largest script passes.
    CScript largest(Filled(MAX_SCRIPT_SIZE, (unsigned char)OP_NOP));
    CDataStream ok;
    ok << largest;
    CScript back;
    ok >> back;
    BB_CHECK(ok.Good());
    BB_CHECK(back == largest);

    // One byte more fails the stream and leaves an empty script.
    CScript tooLarge(Filled(MAX_SCRIPT_SIZE + 1, (unsigned char)OP_NOP));
    CDataStream bad;
    bad << tooLarge;
    CScript rejected;
    rejected.PushOp(OP_NOP);
    bad >> rejected;
    BB_CHECK(!bad.Good());
    BB_CHECK(rejected.Empty());

    // The count promises more bytes than the stream holds.
    CDataStream cut(FromHex("05700102"));
    CScript partial;
    cut >> partial;
    BB_CHECK(!cut.Good());
    BB_CHECK(partial.Empty());

    CDataStream nothing;
    CScript fromNothing;
    nothing >> fromNothing;
    BB_CHECK(!nothing.Good());
}

BB_TEST(script_opcodes_names) {
    BB_CHECK_EQUAL_STR(std::string(GetOpName(OP_DUP)), "OP_DUP");
    BB_CHECK_EQUAL_STR(std::string(GetOpName(OP_FALSE)), "OP_FALSE");
    BB_CHECK_EQUAL_STR(std::string(GetOpName(OP_TRUE)), "OP_1");
    BB_CHECK_EQUAL_STR(std::string(GetOpName(OP_16)), "OP_16");
    BB_CHECK_EQUAL_STR(std::string(GetOpName(OP_PUSHLEN4)), "OP_PUSHLEN4");
    BB_CHECK_EQUAL_STR(std::string(GetOpName(OP_CHECKMULTISIGVERIFY)),
                       "OP_CHECKMULTISIGVERIFY");
    BB_CHECK_EQUAL_STR(std::string(GetOpName(OP_CODESEPARATOR)), "OP_CODESEPARATOR");
    BB_CHECK_EQUAL_STR(std::string(GetOpName(0x01)), "OP_PUSHDATA");
    BB_CHECK_EQUAL_STR(std::string(GetOpName(OP_PUSH_MAX_DIRECT)), "OP_PUSHDATA");
    BB_CHECK_EQUAL_STR(std::string(GetOpName(0x67)), "OP_UNKNOWN");
    BB_CHECK_EQUAL_STR(std::string(GetOpName(OP_INVALID)), "OP_UNKNOWN");
    BB_CHECK_EQUAL_STR(std::string(GetOpName(-1)), "OP_UNKNOWN");
    BB_CHECK_EQUAL_STR(std::string(GetOpName(OPCODE_SPACE)), "OP_UNKNOWN");
}

BB_TEST(script_opcodes_lookup) {
    BB_CHECK(GetOpByName("OP_DUP") == OP_DUP);
    BB_CHECK(GetOpByName("OP_WITHIN") == OP_WITHIN);
    BB_CHECK(GetOpByName("OP_TRUE") == OP_1);
    BB_CHECK(GetOpByName("OP_0") == OP_FALSE);
    BB_CHECK(GetOpByName("OP_FALSE") == OP_FALSE);
    // Names that are not operations, wrong case, partial names.
    BB_CHECK(GetOpByName("OP_PUSHDATA") == OP_INVALID);
    BB_CHECK(GetOpByName("OP_UNKNOWN") == OP_INVALID);
    BB_CHECK(GetOpByName("op_dup") == OP_INVALID);
    BB_CHECK(GetOpByName("DUP") == OP_INVALID);
    BB_CHECK(GetOpByName("OP_DU") == OP_INVALID);
    BB_CHECK(GetOpByName("OP_DUPP") == OP_INVALID);
    BB_CHECK(GetOpByName("") == OP_INVALID);
    BB_CHECK(GetOpByName(NULL) == OP_INVALID);
}

BB_TEST(script_opcodes_table_consistency) {
    int defined = 0;
    for (int op = 0; op < OPCODE_SPACE; op++) {
        std::string name = GetOpName(op);
        if (!IsOpDefined(op)) {
            BB_CHECK_EQUAL_STR(name, "OP_UNKNOWN");
            continue;
        }
        defined++;
        if (op >= 0x01 && op <= OP_PUSH_MAX_DIRECT) {
            BB_CHECK_EQUAL_STR(name, "OP_PUSHDATA");
        } else {
            // Every named operation is found again under its own name.
            BB_CHECK(name.compare(0, 3, "OP_") == 0);
            BB_CHECK(GetOpByName(name.c_str()) == op);
        }
    }
    BB_CHECK(defined == DEFINED_OPCODE_COUNT);

    // The edges of every assigned range.
    BB_CHECK(IsOpDefined(OP_FALSE));
    BB_CHECK(IsOpDefined(OP_16));
    BB_CHECK(IsOpDefined(OP_NOP));
    BB_CHECK(IsOpDefined(OP_RETURN));
    BB_CHECK(!IsOpDefined(0x67));
    BB_CHECK(!IsOpDefined(0x6f));
    BB_CHECK(IsOpDefined(OP_DUP));
    BB_CHECK(IsOpDefined(OP_IFDUP));
    BB_CHECK(IsOpDefined(OP_EQUALVERIFY));
    BB_CHECK(!IsOpDefined(0x82));
    BB_CHECK(!IsOpDefined(0x8f));
    BB_CHECK(IsOpDefined(OP_ADD));
    BB_CHECK(IsOpDefined(OP_WITHIN));
    BB_CHECK(!IsOpDefined(0xa4));
    BB_CHECK(!IsOpDefined(0xaf));
    BB_CHECK(IsOpDefined(OP_RIPEMD160));
    BB_CHECK(IsOpDefined(OP_CODESEPARATOR));
    BB_CHECK(!IsOpDefined(0xb9));
    BB_CHECK(!IsOpDefined(OP_INVALID));
    BB_CHECK(!IsOpDefined(-1));
    BB_CHECK(!IsOpDefined(OPCODE_SPACE));
}
// rename Berkeley DB cursor scope in the RPC path
// rework headers sync window under load
// drop socket timeouts
// relax logging categories
