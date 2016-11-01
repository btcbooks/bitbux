#include "harness.h"

#include <string.h>

#include "core_amount.h"
#include "core_limits.h"
#include "crypto_key.h"
#include "script_opcodes.h"
#include "script_standard.h"
#include "tx_check.h"
#include "tx_fee.h"

namespace {

uint160 FilledKeyId(unsigned char fill) {
    uint160 id;
    memset(id.begin(), fill, id.size());
    return id;
}

CTransaction MakeSpend() {
    CTransaction tx;
    tx.m_vin.push_back(CTxIn(COutPoint(uint256(1), 0)));
    tx.m_vout.push_back(CTxOut(1000, MakePayToKeyHash(FilledKeyId(0x11))));
    return tx;
}

CTransaction MakeCoinbase(size_t scriptSize) {
    CTransaction tx;
    CTxIn in;
    in.m_scriptSig = CScript(ByteVec(scriptSize, (unsigned char)OP_NOP));
    tx.m_vin.push_back(in);
    tx.m_vout.push_back(CTxOut(40 * COIN, MakePayToKeyHash(FilledKeyId(0x11))));
    return tx;
}

std::string CheckReason(const CTransaction& tx) {
    std::string reason = "accepted";
    if (CheckTransaction(tx, &reason)) {
        return "accepted";
    }
    return reason;
}

std::string StandardReason(const CTransaction& tx) {
    std::string reason = "accepted";
    if (IsStandardTransaction(tx, &reason)) {
        return "accepted";
    }
    return reason;
}

} // namespace

BB_TEST(tx_check_accepts_plain_spend) {
    CTransaction tx = MakeSpend();
    BB_CHECK_EQUAL_STR(CheckReason(tx), "accepted");
    BB_CHECK(CheckTransaction(tx, NULL));
}

BB_TEST(tx_check_empty_lists) {
    CTransaction tx = MakeSpend();
    tx.m_vin.clear();
    BB_CHECK_EQUAL_STR(CheckReason(tx), "no inputs");
    BB_CHECK(!CheckTransaction(tx, NULL));

    tx = MakeSpend();
    tx.m_vout.clear();
    BB_CHECK_EQUAL_STR(CheckReason(tx), "no outputs");

    BB_CHECK_EQUAL_STR(CheckReason(CTransaction()), "no inputs");
}

BB_TEST(tx_check_size_boundary) {
    CTransaction tx = MakeSpend();
    tx.m_vout[0].m_scriptPubKey.Clear();
    unsigned int baseSize = tx.GetSerializeSize();

    // A script this long takes a five-byte count instead of the single
    // byte of the empty one.
    const unsigned int extraCountBytes = 4;
    size_t scriptSize = MAX_TX_SIZE - baseSize - extraCountBytes;
    tx.m_vout[0].m_scriptPubKey = CScript(ByteVec(scriptSize, (unsigned char)OP_NOP));
    BB_CHECK(tx.GetSerializeSize() == MAX_TX_SIZE);
    BB_CHECK_EQUAL_STR(CheckReason(tx), "accepted");

    tx.m_vout[0].m_scriptPubKey = CScript(ByteVec(scriptSize + 1, (unsigned char)OP_NOP));
    BB_CHECK(tx.GetSerializeSize() == MAX_TX_SIZE + 1);
    BB_CHECK_EQUAL_STR(CheckReason(tx), "transaction too large");
}

BB_TEST(tx_check_output_amounts) {
    CTransaction tx = MakeSpend();
    tx.m_vout[0].m_value = -1;
    BB_CHECK_EQUAL_STR(CheckReason(tx), "negative output value");

    tx.m_vout[0].m_value = 0;
    BB_CHECK_EQUAL_STR(CheckReason(tx), "accepted");

    tx.m_vout[0].m_value = MAX_MONEY;
    BB_CHECK_EQUAL_STR(CheckReason(tx), "accepted");

    tx.m_vout[0].m_value = MAX_MONEY + 1;
    BB_CHECK_EQUAL_STR(CheckReason(tx), "output value too large");
}

BB_TEST(tx_check_output_total) {
    CTransaction tx = MakeSpend();
    tx.m_vout[0].m_value = MAX_MONEY - 1;
    tx.m_vout.push_back(CTxOut(1, MakePayToKeyHash(FilledKeyId(0x22))));
    BB_CHECK_EQUAL_STR(CheckReason(tx), "accepted");

    tx.m_vout[1].m_value = 2;
    BB_CHECK_EQUAL_STR(CheckReason(tx), "total output value out of range");

    tx.m_vout[0].m_value = MAX_MONEY;
    tx.m_vout[1].m_value = MAX_MONEY;
    BB_CHECK_EQUAL_STR(CheckReason(tx), "total output value out of range");
}

BB_TEST(tx_check_duplicate_inputs) {
    CTransaction tx = MakeSpend();
    tx.m_vin.push_back(CTxIn(COutPoint(uint256(1), 1)));
    BB_CHECK_EQUAL_STR(CheckReason(tx), "accepted");

    tx.m_vin.push_back(CTxIn(COutPoint(uint256(1), 0)));
    BB_CHECK_EQUAL_STR(CheckReason(tx), "duplicate input");

    // The same outpoint is a duplicate whatever the rest of the input says.
    tx.m_vin[2].m_sequence = 3;
    tx.m_vin[2].m_scriptSig = CScript().PushOp(OP_1);
    BB_CHECK_EQUAL_STR(CheckReason(tx), "duplicate input");
}

BB_TEST(tx_check_coinbase_script_size) {
    BB_CHECK_EQUAL_STR(CheckReason(MakeCoinbase(0)), "coinbase script size out of range");
    BB_CHECK_EQUAL_STR(CheckReason(MakeCoinbase(COINBASE_SCRIPT_MIN_SIZE - 1)),
                       "coinbase script size out of range");
    BB_CHECK_EQUAL_STR(CheckReason(MakeCoinbase(COINBASE_SCRIPT_MIN_SIZE)), "accepted");
    BB_CHECK_EQUAL_STR(CheckReason(MakeCoinbase(COINBASE_SCRIPT_MAX_SIZE)), "accepted");
    BB_CHECK_EQUAL_STR(CheckReason(MakeCoinbase(COINBASE_SCRIPT_MAX_SIZE + 1)),
                       "coinbase script size out of range");
}

BB_TEST(tx_check_null_input_outside_coinbase) {
    CTransaction tx = MakeSpend();
    tx.m_vin.push_back(CTxIn());
    BB_CHECK(!tx.IsCoinBase());
    BB_CHECK_EQUAL_STR(CheckReason(tx), "null input outside coinbase");

    // An empty script is fine for an ordinary input.
    CTransaction spend = MakeSpend();
    BB_CHECK(spend.m_vin[0].m_scriptSig.Empty());
    BB_CHECK_EQUAL_STR(CheckReason(spend), "accepted");
}

BB_TEST(tx_check_standard_output_kinds) {
    CTransaction tx = MakeSpend();
    BB_CHECK_EQUAL_STR(StandardReason(tx), "accepted");
    BB_CHECK(IsStandardTransaction(tx, NULL));

    CKey key;
    BB_CHECK(key.SetSecret(ByteVec(SECRET_SIZE, 0x05)));
    tx.m_vout[0].m_scriptPubKey = MakePayToPubKey(key.GetPubKey());
    BB_CHECK_EQUAL_STR(StandardReason(tx), "accepted");

    tx.m_vout[0].m_scriptPubKey = CScript().PushOp(OP_1);
    BB_CHECK_EQUAL_STR(StandardReason(tx), "output script not standard");
    BB_CHECK(!IsStandardTransaction(tx, NULL));

    tx.m_vout[0].m_scriptPubKey = CScript();
    BB_CHECK_EQUAL_STR(StandardReason(tx), "output script not standard");
}

BB_TEST(tx_check_standard_version) {
    CTransaction tx = MakeSpend();
    tx.m_version = TX_CURRENT_VERSION + 1;
    BB_CHECK_EQUAL_STR(StandardReason(tx), "unknown version");
    tx.m_version = 0;
    BB_CHECK_EQUAL_STR(StandardReason(tx), "unknown version");
}

BB_TEST(tx_check_standard_input_script) {
    // A two-byte length push costs three bytes on top of its data.
    const size_t pushOverhead = 3;
    CTransaction tx = MakeSpend();
    ByteVec data(MAX_STANDARD_INPUT_SCRIPT_SIZE - pushOverhead, 0x01);
    tx.m_vin[0].m_scriptSig = CScript().PushData(data);
    BB_CHECK(tx.m_vin[0].m_scriptSig.Size() == MAX_STANDARD_INPUT_SCRIPT_SIZE);
    BB_CHECK_EQUAL_STR(StandardReason(tx), "accepted");

    data.push_back(0x01);
    tx.m_vin[0].m_scriptSig = CScript().PushData(data);
    BB_CHECK(tx.m_vin[0].m_scriptSig.Size() == MAX_STANDARD_INPUT_SCRIPT_SIZE + 1);
    BB_CHECK_EQUAL_STR(StandardReason(tx), "input script too large");

    tx.m_vin[0].m_scriptSig = CScript().PushInt(5).PushOp(OP_DUP);
    BB_CHECK_EQUAL_STR(StandardReason(tx), "input script not push only");
}

BB_TEST(tx_check_standard_dust) {
    CTransaction tx = MakeSpend();
    tx.m_vout[0].m_value = DUST_THRESHOLD;
    BB_CHECK_EQUAL_STR(StandardReason(tx), "accepted");
    tx.m_vout[0].m_value = DUST_THRESHOLD - 1;
    BB_CHECK_EQUAL_STR(StandardReason(tx), "dust output");
    tx.m_vout[0].m_value = 0;
    BB_CHECK_EQUAL_STR(StandardReason(tx), "dust output");
}

BB_TEST(tx_check_standard_data_carrier) {
    ByteVec note(8, 0x42);
    CTransaction tx = MakeSpend();
    tx.m_vout.push_back(CTxOut(0, MakeDataCarrier(note)));
    BB_CHECK_EQUAL_STR(StandardReason(tx), "accepted");

    // Burning a little is dust like anywhere else; burning nothing is not.
    tx.m_vout[1].m_value = 1;
    BB_CHECK_EQUAL_STR(StandardReason(tx), "dust output");
    tx.m_vout[1].m_value = DUST_THRESHOLD;
    BB_CHECK_EQUAL_STR(StandardReason(tx), "accepted");

    tx.m_vout[1] = CTxOut(0, MakeDataCarrier(ByteVec()));
    BB_CHECK_EQUAL_STR(StandardReason(tx), "accepted");
}
// consolidate version message parse
// relax peer handshake validation in the RPC path
// document addr relay in the p2p layer
