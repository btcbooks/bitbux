#include "harness.h"

#include <string.h>

#include "core_chain_params.h"
#include "core_limits.h"
#include "core_serialize.h"
#include "encoding_hex.h"
#include "script_opcodes.h"
#include "script_standard.h"
#include "tx_transaction.h"

namespace {

// Two inputs, two key hash outputs; the wire form below was produced by
// the independent reference of the format.
const char* const FIXED_TX_HEX =
    "0100000002"
    "0700000000000000000000000000000000000000000000000000000000000000"
    "00000000" "00" "ffffffff"
    "0800000000000000000000000000000000000000000000000000000000000000"
    "01000000" "00" "05000000"
    "02"
    "e803000000000000" "1970b214111111111111111111111111111111111111111181b4"
    "d007000000000000" "1970b214222222222222222222222222222222222222222281b4"
    "00000000";
const char* const FIXED_TX_HASH =
    "6d9039fca353cf128538cdbb61b0a42bb22493e2e56a7c1a00a18f16ca7aa640";
const unsigned int FIXED_TX_SIZE = 160;

const char* const GENESIS_TX_HEX =
    "01000000010000000000000000000000000000000000000000000000000000000000000000"
    "ffffffff3a39426974627578206c6564676572206f70656e733a20706f737461676520666f"
    "722061206c65747465722c206120706167652c20612066696c65ffffffff0100286bee0000"
    "0000016600000000";

uint160 FilledKeyId(unsigned char fill) {
    uint160 id;
    memset(id.begin(), fill, id.size());
    return id;
}

CTransaction MakeFixedTx() {
    CTransaction tx;
    tx.m_vin.push_back(CTxIn(COutPoint(uint256(7), 0)));
    tx.m_vin.push_back(CTxIn(COutPoint(uint256(8), 1), CScript(), 5));
    tx.m_vout.push_back(CTxOut(1000, MakePayToKeyHash(FilledKeyId(0x11))));
    tx.m_vout.push_back(CTxOut(2000, MakePayToKeyHash(FilledKeyId(0x22))));
    return tx;
}

std::string WireHex(const CTransaction& tx) {
    CDataStream s;
    s << tx;
    return HexEncode(s.Data(), s.Size());
}

ByteVec FixedTxBytes() {
    ByteVec bytes;
    HexDecode(FIXED_TX_HEX, bytes);
    return bytes;
}

} // namespace

BB_TEST(tx_serialize_outpoint_null_and_wire) {
    COutPoint def;
    BB_CHECK(def.IsNull());
    CDataStream s;
    s << def;
    BB_CHECK_EQUAL_STR(HexEncode(s.Data(), s.Size()),
        "0000000000000000000000000000000000000000000000000000000000000000ffffffff");

    COutPoint zeroIndex(uint256(), 0);
    BB_CHECK(!zeroIndex.IsNull());
    COutPoint nullIndexOnly(uint256(1), OUTPOINT_NULL_INDEX);
    BB_CHECK(!nullIndexOnly.IsNull());

    COutPoint point(uint256(0x0102), 0x0a0b0c0d);
    CDataStream w;
    w << point;
    BB_CHECK_EQUAL_STR(HexEncode(w.Data(), w.Size()),
        "02010000000000000000000000000000000000000000000000000000000000000d0c0b0a");
    COutPoint back;
    w >> back;
    BB_CHECK(w.Good());
    BB_CHECK(w.Empty());
    BB_CHECK(back == point);

    point.SetNull();
    BB_CHECK(point.IsNull());
}

BB_TEST(tx_serialize_outpoint_order) {
    COutPoint a(uint256(1), 5);
    COutPoint b(uint256(1), 6);
    COutPoint c(uint256(2), 0);
    BB_CHECK(a < b);
    BB_CHECK(!(b < a));
    BB_CHECK(b < c);
    BB_CHECK(!(c < b));
    BB_CHECK(a < c);
    BB_CHECK(!(a < a));
    BB_CHECK(a != b);
    BB_CHECK(a == COutPoint(uint256(1), 5));
}

BB_TEST(tx_serialize_outpoint_truncated) {
    ByteVec bytes(35, 0x01);
    CDataStream s(bytes);
    COutPoint point;
    s >> point;
    BB_CHECK(!s.Good());
}

BB_TEST(tx_serialize_inout_defaults) {
    CTxIn in;
    BB_CHECK(in.m_prevout.IsNull());
    BB_CHECK(in.m_scriptSig.Empty());
    BB_CHECK(in.m_sequence == SEQUENCE_FINAL);
    BB_CHECK(in.IsFinal());
    in.m_sequence = SEQUENCE_FINAL - 1;
    BB_CHECK(!in.IsFinal());

    CTxOut out;
    BB_CHECK(out.IsNull());
    BB_CHECK(out.m_value == -1);
    out.m_value = 0;
    BB_CHECK(!out.IsNull());
    out.SetNull();
    BB_CHECK(out.IsNull());

    CTxOut withScript(-1, CScript().PushOp(OP_RETURN));
    BB_CHECK(!withScript.IsNull());
}

BB_TEST(tx_serialize_inout_wire) {
    CTxIn in(COutPoint(uint256(7), 3), CScript().PushOp(OP_1), 9);
    CDataStream s;
    s << in;
    BB_CHECK_EQUAL_STR(HexEncode(s.Data(), s.Size()),
        "0700000000000000000000000000000000000000000000000000000000000000"
        "03000000" "0150" "09000000");
    CTxIn inBack;
    s >> inBack;
    BB_CHECK(s.Good());
    BB_CHECK(inBack == in);

    CTxOut out(0x0102030405060708LL, CScript().PushOp(OP_RETURN));
    CDataStream t;
    t << out;
    BB_CHECK_EQUAL_STR(HexEncode(t.Data(), t.Size()), "0807060504030201" "0166");
    CTxOut outBack;
    t >> outBack;
    BB_CHECK(t.Good());
    BB_CHECK(outBack == out);
    BB_CHECK(outBack != CTxOut(1, CScript().PushOp(OP_RETURN)));
}

BB_TEST(tx_serialize_fixed_wire_form) {
    CTransaction tx = MakeFixedTx();
    BB_CHECK_EQUAL_STR(WireHex(tx), FIXED_TX_HEX);
    BB_CHECK_EQUAL_STR(tx.GetHash().GetHex(), FIXED_TX_HASH);
    BB_CHECK(tx.GetSerializeSize() == FIXED_TX_SIZE);
}

BB_TEST(tx_serialize_round_trip) {
    CDataStream s(FixedTxBytes());
    CTransaction tx;
    s >> tx;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(tx == MakeFixedTx());
    BB_CHECK_EQUAL_STR(tx.GetHash().GetHex(), FIXED_TX_HASH);

    // Negative version and a lock time survive unchanged.
    tx.m_version = -5;
    tx.m_lockTime = 0xfffffffe;
    CDataStream again;
    again << tx;
    CTransaction copy;
    again >> copy;
    BB_CHECK(again.Good());
    BB_CHECK(copy == tx);
    BB_CHECK(copy.m_version == -5);
    BB_CHECK(copy.m_lockTime == 0xfffffffe);
    BB_CHECK(copy != MakeFixedTx());
}

BB_TEST(tx_serialize_every_truncation_fails) {
    ByteVec bytes = FixedTxBytes();
    BB_CHECK(bytes.size() == FIXED_TX_SIZE);
    for (size_t len = 0; len < bytes.size(); ++len) {
        CDataStream s(&bytes[0], len);
        CTransaction tx;
        s >> tx;
        BB_CHECK(!s.Good());
        BB_CHECK(tx.IsNull());
    }
}

BB_TEST(tx_serialize_input_count_bounded) {
    // Version, then a count of 65535 inputs with only a few bytes behind it.
    ByteVec bytes;
    HexDecode("01000000" "fdffff" "0000000000", bytes);
    CDataStream s(bytes);
    CTransaction tx;
    s >> tx;
    BB_CHECK(!s.Good());
    BB_CHECK(tx.IsNull());

    // A count of 2^24 would take gigabytes if it were believed.
    ByteVec large;
    HexDecode("01000000" "fe00000001" "00", large);
    CDataStream t(large);
    t >> tx;
    BB_CHECK(!t.Good());
    BB_CHECK(tx.IsNull());
}

BB_TEST(tx_serialize_output_count_bounded) {
    // One complete input, then an output count far above what is left.
    ByteVec bytes;
    HexDecode("01000000" "01"
              "0700000000000000000000000000000000000000000000000000000000000000"
              "00000000" "00" "ffffffff"
              "fdffff" "00000000", bytes);
    CDataStream s(bytes);
    CTransaction tx;
    s >> tx;
    BB_CHECK(!s.Good());
    BB_CHECK(tx.IsNull());
}

BB_TEST(tx_serialize_rejects_long_count_form) {
    // One input announced with a three-byte count where one byte suffices.
    std::string hex = FIXED_TX_HEX;
    std::string padded = hex.substr(0, 8) + "fd0200" + hex.substr(10);
    ByteVec bytes;
    BB_CHECK(HexDecode(padded, bytes));
    CDataStream s(bytes);
    CTransaction tx;
    s >> tx;
    BB_CHECK(!s.Good());
    BB_CHECK(tx.IsNull());
}

BB_TEST(tx_serialize_genesis_coinbase) {
    const CChainParams& params = ParamsFor(NETWORK_MAIN);
    const char* message = params.m_genesisMessage;
    CTransaction tx;
    CTxIn in;
    in.m_scriptSig = CScript().PushData((const unsigned char*)message, strlen(message));
    tx.m_vin.push_back(in);
    tx.m_vout.push_back(CTxOut(params.m_initialSubsidy, CScript().PushOp(OP_RETURN)));

    BB_CHECK(tx.IsCoinBase());
    BB_CHECK_EQUAL_STR(WireHex(tx), GENESIS_TX_HEX);
    BB_CHECK_EQUAL_STR(tx.GetHash().GetHex(),
        "c7965c558a42b30f974ca2a6a4af2c0119a89aeec1b1493b762dc7afc1f8f9de");
    BB_CHECK_EQUAL_STR(tx.GetHash().GetHex(), params.m_genesisMerkleHex);
    BB_CHECK(tx.GetSerializeSize() == strlen(GENESIS_TX_HEX) / 2);
}

BB_TEST(tx_serialize_empty_transaction) {
    CTransaction tx;
    BB_CHECK(tx.IsNull());
    BB_CHECK_EQUAL_STR(WireHex(tx), "01000000" "00" "00" "00000000");
    BB_CHECK(tx.GetSerializeSize() == 10);

    ByteVec bytes;
    HexDecode("01000000000000000000", bytes);
    CDataStream s(bytes);
    CTransaction back;
    back.m_lockTime = 77;
    s >> back;
    BB_CHECK(s.Good());
    BB_CHECK(back == tx);
}
