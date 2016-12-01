#include "harness.h"

#include <string.h>

#include "core_amount.h"
#include "crypto_key.h"
#include "keystore_basic.h"
#include "script_interpreter.h"
#include "script_opcodes.h"
#include "script_standard.h"
#include "tx_builder.h"
#include "tx_check.h"
#include "tx_fee.h"
#include "tx_sign.h"

namespace {

const int64 RATE = 1000;
const int64 PAYMENT = 50000;

uint160 FilledKeyId(unsigned char fill) {
    uint160 id;
    memset(id.begin(), fill, id.size());
    return id;
}

// One key owning the coins, and builders spending one of its outputs.
class CBuilderFixture {
public:
    CBuilderFixture();

    // A builder with one input of the given value and one payment.
    void Prepare(CTxBuilder& builder, int64 inputValue) const;

    CBasicKeyStore m_store;
    CKey m_key;
    CScript m_ownScript;
    uint160 m_payee;
    uint160 m_changeId;
};

CBuilderFixture::CBuilderFixture() {
    m_key.SetSecret(ByteVec(SECRET_SIZE, 0x07));
    m_store.AddKey(m_key);
    m_ownScript = MakePayToKeyHash(m_key.GetPubKey().GetId());
    m_payee = FilledKeyId(0x21);
    m_changeId = FilledKeyId(0x31);
}

void CBuilderFixture::Prepare(CTxBuilder& builder, int64 inputValue) const {
    builder.SetFeePerKb(RATE);
    builder.AddInput(COutPoint(uint256(50), 0), m_ownScript, inputValue);
    builder.AddOutput(m_payee, PAYMENT);
    builder.SetChange(m_changeId);
}

} // namespace

BB_TEST(tx_builder_with_change) {
    CBuilderFixture f;
    CTxBuilder builder;
    f.Prepare(builder, 100000);
    BB_CHECK(builder.InputCount() == 1);
    BB_CHECK(builder.OutputCount() == 1);
    BB_CHECK(builder.GetInputTotal() == 100000);
    BB_CHECK(builder.GetOutputTotal() == PAYMENT);
    BB_CHECK(builder.GetFeePerKb() == RATE);

    CTransaction tx;
    int64 fee = -1;
    std::string reason;
    BB_CHECK(builder.Build(f.m_store, tx, &fee, &reason));
    BB_CHECK_EQUAL_STR(reason, "");

    // One input and two outputs are estimated at 226 bytes: one fee unit.
    BB_CHECK(fee == 1000);
    BB_CHECK(tx.m_vin.size() == 1);
    BB_CHECK(tx.m_vout.size() == 2);
    BB_CHECK(tx.m_vout[0] == CTxOut(PAYMENT, MakePayToKeyHash(f.m_payee)));
    BB_CHECK(tx.m_vout[1] == CTxOut(49000, MakePayToKeyHash(f.m_changeId)));
    BB_CHECK(tx.m_vin[0].m_prevout == COutPoint(uint256(50), 0));
    BB_CHECK(tx.GetSerializeSize() <= EstimateTxSize(1, 2));

    int error = SCRIPT_OK;
    BB_CHECK(VerifyInput(f.m_ownScript, tx, 0, &error));
    BB_CHECK(CheckTransaction(tx, NULL));
    BB_CHECK(IsStandardTransaction(tx, NULL));
}

BB_TEST(tx_builder_change_boundary) {
    CBuilderFixture f;

    // Exactly the dust threshold left over: it becomes an output.
    CTxBuilder atThreshold;
    f.Prepare(atThreshold, PAYMENT + 1000 + DUST_THRESHOLD);
    CTransaction tx;
    int64 fee = -1;
    BB_CHECK(atThreshold.Build(f.m_store, tx, &fee, NULL));
    BB_CHECK(tx.m_vout.size() == 2);
    BB_CHECK(tx.m_vout.size() == 2 && tx.m_vout[1].m_value == DUST_THRESHOLD);
    BB_CHECK(fee == 1000);

    // One grain less: no change output, the remainder goes to the fee.
    CTxBuilder belowThreshold;
    f.Prepare(belowThreshold, PAYMENT + 1000 + DUST_THRESHOLD - 1);
    BB_CHECK(belowThreshold.Build(f.m_store, tx, &fee, NULL));
    BB_CHECK(tx.m_vout.size() == 1);
    BB_CHECK(fee == 1000 + DUST_THRESHOLD - 1);
    BB_CHECK(tx.GetValueOut() == PAYMENT);
}

BB_TEST(tx_builder_exact_amount) {
    CBuilderFixture f;
    CTxBuilder builder;
    f.Prepare(builder, PAYMENT + 1000);
    CTransaction tx;
    int64 fee = -1;
    BB_CHECK(builder.Build(f.m_store, tx, &fee, NULL));
    BB_CHECK(tx.m_vout.size() == 1);
    BB_CHECK(fee == 1000);
}

BB_TEST(tx_builder_insufficient_funds) {
    CBuilderFixture f;
    CTransaction tx;
    int64 fee = -1;
    std::string reason;

    // Covers the payment but not the fee.
    CTxBuilder shortOfFee;
    f.Prepare(shortOfFee, PAYMENT + 999);
    tx.m_lockTime = 5;
    tx.m_vin.push_back(CTxIn());
    BB_CHECK(!shortOfFee.Build(f.m_store, tx, &fee, &reason));
    BB_CHECK_EQUAL_STR(reason, "inputs do not cover outputs and fee");
    BB_CHECK(tx.IsNull());
    BB_CHECK(fee == -1);

    // Does not even cover the payment.
    CTxBuilder shortOfPayment;
    f.Prepare(shortOfPayment, PAYMENT - 1);
    reason.clear();
    BB_CHECK(!shortOfPayment.Build(f.m_store, tx, &fee, &reason));
    BB_CHECK_EQUAL_STR(reason, "inputs do not cover outputs and fee");
    BB_CHECK(!shortOfPayment.Build(f.m_store, tx, NULL, NULL));
}

BB_TEST(tx_builder_zero_fee_rate) {
    CBuilderFixture f;
    CTxBuilder builder;
    f.Prepare(builder, 100000);
    builder.SetFeePerKb(0);
    CTransaction tx;
    int64 fee = -1;
    BB_CHECK(builder.Build(f.m_store, tx, &fee, NULL));
    BB_CHECK(fee == 0);
    BB_CHECK(tx.m_vout.size() == 2);
    BB_CHECK(tx.GetValueOut() == 100000);

    // A negative rate is treated as no fee.
    builder.SetFeePerKb(-5);
    BB_CHECK(builder.GetFeePerKb() == 0);
}

BB_TEST(tx_builder_needs_change_key) {
    CBuilderFixture f;
    CTxBuilder builder;
    builder.SetFeePerKb(RATE);
    builder.AddInput(COutPoint(uint256(50), 0), f.m_ownScript, 100000);
    builder.AddOutput(f.m_payee, PAYMENT);

    CTransaction tx;
    std::string reason;
    BB_CHECK(!builder.Build(f.m_store, tx, NULL, &reason));
    BB_CHECK_EQUAL_STR(reason, "no change key for the surplus");
    BB_CHECK(tx.IsNull());

    // A remainder below the dust threshold needs no change key.
    CTxBuilder tight;
    tight.SetFeePerKb(RATE);
    tight.AddInput(COutPoint(uint256(50), 0), f.m_ownScript, PAYMENT + 1200);
    tight.AddOutput(f.m_payee, PAYMENT);
    int64 fee = -1;
    BB_CHECK(tight.Build(f.m_store, tx, &fee, NULL));
    BB_CHECK(fee == 1200);
}

BB_TEST(tx_builder_rejects_bad_requests) {
    CBuilderFixture f;
    CTransaction tx;
    std::string reason;

    CTxBuilder noInputs;
    noInputs.AddOutput(f.m_payee, PAYMENT);
    BB_CHECK(!noInputs.Build(f.m_store, tx, NULL, &reason));
    BB_CHECK_EQUAL_STR(reason, "no inputs");

    CTxBuilder noOutputs;
    noOutputs.AddInput(COutPoint(uint256(50), 0), f.m_ownScript, 100000);
    BB_CHECK(!noOutputs.Build(f.m_store, tx, NULL, &reason));
    BB_CHECK_EQUAL_STR(reason, "no outputs");

    CTxBuilder dust;
    f.Prepare(dust, 100000);
    dust.AddOutput(f.m_payee, DUST_THRESHOLD - 1);
    BB_CHECK(!dust.Build(f.m_store, tx, NULL, &reason));
    BB_CHECK_EQUAL_STR(reason, "dust output");

    CTxBuilder negative;
    f.Prepare(negative, 100000);
    negative.AddOutput(f.m_payee, -1);
    BB_CHECK(!negative.Build(f.m_store, tx, NULL, &reason));
    BB_CHECK_EQUAL_STR(reason, "output value out of range");

    CTxBuilder hugeInput;
    f.Prepare(hugeInput, MAX_MONEY + 1);
    BB_CHECK(!hugeInput.Build(f.m_store, tx, NULL, &reason));
    BB_CHECK_EQUAL_STR(reason, "input value out of range");
}

BB_TEST(tx_builder_missing_key) {
    CBuilderFixture f;
    CTxBuilder builder;
    builder.SetFeePerKb(RATE);
    builder.AddInput(COutPoint(uint256(50), 0), MakePayToKeyHash(FilledKeyId(0x77)), 100000);
    builder.AddOutput(f.m_payee, PAYMENT);
    builder.SetChange(f.m_changeId);

    CTransaction tx;
    std::string reason;
    BB_CHECK(!builder.Build(f.m_store, tx, NULL, &reason));
    BB_CHECK_EQUAL_STR(reason, "cannot sign input 0");
    BB_CHECK(tx.IsNull());
}

BB_TEST(tx_builder_several_inputs_and_forms) {
    CBuilderFixture f;
    CKey second;
    BB_CHECK(second.SetSecret(ByteVec(SECRET_SIZE, 0x09)));
    BB_CHECK(f.m_store.AddKey(second));
    CScript payToKey = MakePayToPubKey(second.GetPubKey());

    CTxBuilder builder;
    builder.SetFeePerKb(RATE);
    builder.AddInput(COutPoint(uint256(50), 0), f.m_ownScript, 30000);
    builder.AddInput(COutPoint(uint256(51), 2), payToKey, 40000);
    builder.AddOutput(f.m_payee, PAYMENT);
    builder.AddOutput(MakeDataCarrier(ByteVec(4, 0x42)), 0);
    builder.SetChange(f.m_changeId);
    BB_CHECK(builder.InputCount() == 2);
    BB_CHECK(builder.OutputCount() == 2);
    BB_CHECK(builder.GetInputTotal() == 70000);

    CTransaction tx;
    int64 fee = -1;
    std::string reason;
    BB_CHECK(builder.Build(f.m_store, tx, &fee, &reason));
    BB_CHECK_EQUAL_STR(reason, "");

    // Two inputs and three outputs are estimated below one fee unit.
    BB_CHECK(fee == 1000);
    BB_CHECK(tx.m_vin.size() == 2);
    BB_CHECK(tx.m_vout.size() == 3);
    BB_CHECK(tx.m_vout.size() == 3 && tx.m_vout[2].m_value == 70000 - PAYMENT - 1000);
    int error = SCRIPT_OK;
    BB_CHECK(VerifyInput(f.m_ownScript, tx, 0, &error));
    BB_CHECK(VerifyInput(payToKey, tx, 1, &error));
    BB_CHECK(IsStandardTransaction(tx, NULL));

    // Signed with SIGHASH_ALL: touching an output invalidates both inputs.
    CTransaction changed = tx;
    changed.m_vout[0].m_value -= 1;
    BB_CHECK(!VerifyInput(f.m_ownScript, changed, 0, &error));
    BB_CHECK(!VerifyInput(payToKey, changed, 1, &error));
}

BB_TEST(tx_builder_clear) {
    CBuilderFixture f;
    CTxBuilder builder;
    f.Prepare(builder, 100000);
    builder.SetFeePerKb(2500);
    builder.Clear();
    BB_CHECK(builder.InputCount() == 0);
    BB_CHECK(builder.OutputCount() == 0);
    BB_CHECK(builder.GetInputTotal() == 0);
    BB_CHECK(builder.GetOutputTotal() == 0);
    BB_CHECK(builder.GetFeePerKb() == 2500);

    // The change key is forgotten as well.
    builder.AddInput(COutPoint(uint256(50), 0), f.m_ownScript, 100000);
    builder.AddOutput(f.m_payee, PAYMENT);
    CTransaction tx;
    std::string reason;
    BB_CHECK(!builder.Build(f.m_store, tx, NULL, &reason));
    BB_CHECK_EQUAL_STR(reason, "no change key for the surplus");
}
// fix chain reorg walk
// optimize ban score accounting
