#include "harness.h"

#include <string.h>

#include "core_limits.h"
#include "crypto_key.h"
#include "keystore_basic.h"
#include "script_interpreter.h"
#include "script_opcodes.h"
#include "script_standard.h"
#include "tx_sign.h"

namespace {

const char* const HASH_ONE =
    "0000000000000000000000000000000000000000000000000000000000000001";

uint160 FilledKeyId(unsigned char fill) {
    uint160 id;
    memset(id.begin(), fill, id.size());
    return id;
}

// The transaction of the digest vectors: the same one the independent
// reference of the format was run on.
CTransaction MakeVectorTx() {
    CTransaction tx;
    tx.m_vin.push_back(CTxIn(COutPoint(uint256(7), 0)));
    tx.m_vin.push_back(CTxIn(COutPoint(uint256(8), 1), CScript(), 5));
    tx.m_vout.push_back(CTxOut(1000, MakePayToKeyHash(FilledKeyId(0x11))));
    tx.m_vout.push_back(CTxOut(2000, MakePayToKeyHash(FilledKeyId(0x22))));
    return tx;
}

CKey MakeKey(unsigned char fill) {
    CKey key;
    key.SetSecret(ByteVec(SECRET_SIZE, fill));
    return key;
}

// Two keys, the outputs they own and a transaction spending both.
class CSignFixture {
public:
    CSignFixture();

    // Signs input nIn with the given hash type and checks that it verifies.
    bool SignAndVerify(unsigned int nIn, int hashType);
    bool Verifies(const CTransaction& tx, unsigned int nIn) const;

    CBasicKeyStore m_store;
    CKey m_key1;
    CKey m_key2;
    CScript m_script1;
    CScript m_script2;
    CTransaction m_tx;
};

CSignFixture::CSignFixture() {
    m_key1 = MakeKey(0x01);
    m_key2 = MakeKey(0x02);
    m_store.AddKey(m_key1);
    m_store.AddKey(m_key2);
    m_script1 = MakePayToKeyHash(m_key1.GetPubKey().GetId());
    m_script2 = MakePayToKeyHash(m_key2.GetPubKey().GetId());
    m_tx.m_vin.push_back(CTxIn(COutPoint(uint256(100), 0)));
    m_tx.m_vin.push_back(CTxIn(COutPoint(uint256(101), 3)));
    m_tx.m_vout.push_back(CTxOut(5000, MakePayToKeyHash(FilledKeyId(0x33))));
    m_tx.m_vout.push_back(CTxOut(7000, MakePayToKeyHash(FilledKeyId(0x44))));
}

bool CSignFixture::Verifies(const CTransaction& tx, unsigned int nIn) const {
    int error = SCRIPT_OK;
    return VerifyInput(nIn == 0 ? m_script1 : m_script2, tx, nIn, &error);
}

bool CSignFixture::SignAndVerify(unsigned int nIn, int hashType) {
    if (!SignInput(m_store, nIn == 0 ? m_script1 : m_script2, m_tx, nIn, hashType)) {
        return false;
    }
    return Verifies(m_tx, nIn);
}

} // namespace

BB_TEST(tx_sign_digest_vectors) {
    CTransaction tx = MakeVectorTx();
    CScript sub = MakePayToKeyHash(FilledKeyId(0x11));

    BB_CHECK_EQUAL_STR(SignatureHash(sub, tx, 0, SIGHASH_ALL).GetHex(),
        "acc6e1941c587853d51f64f4fda288f537e2f81a5f3bfa43a9c934e85ad10be1");
    BB_CHECK_EQUAL_STR(SignatureHash(sub, tx, 1, SIGHASH_ALL).GetHex(),
        "3a4c49cc16abb86fa2dee758f45f46ff38e76db43eb6355a68ecde696c66c39d");
    BB_CHECK_EQUAL_STR(SignatureHash(sub, tx, 0, SIGHASH_NONE).GetHex(),
        "e3445f9d2bc886db4970d7e5cb0988c1928d4ca3572c6fb84bf2704544f65564");
    BB_CHECK_EQUAL_STR(SignatureHash(sub, tx, 0, SIGHASH_SINGLE).GetHex(),
        "b0bc498ef61187c933fa0cdfd3dc7009dfb1fd2e5a48c0ff3a88846dbf819da0");
    BB_CHECK_EQUAL_STR(SignatureHash(sub, tx, 1, SIGHASH_SINGLE).GetHex(),
        "7fc9e418e2c7c9dd8a42ce8ae236f6f1a59419100e6ff7c515e7da97670dec8c");
    BB_CHECK_EQUAL_STR(SignatureHash(sub, tx, 0, SIGHASH_ALL | SIGHASH_ANYONECANPAY).GetHex(),
        "71bc56f91f5bef5bdfe133e6472373efac370249dd1611d50dd4d5cccae7c4c6");
    BB_CHECK_EQUAL_STR(SignatureHash(sub, tx, 1, SIGHASH_NONE | SIGHASH_ANYONECANPAY).GetHex(),
        "001fbe102b3dfbea5f4283a9014394329a4baa00455f2e9743e3212b3569e22f");
    BB_CHECK_EQUAL_STR(SignatureHash(sub, tx, 1, SIGHASH_SINGLE | SIGHASH_ANYONECANPAY).GetHex(),
        "c4f4dc9c6f2081fbc47e7d8a14d9bd92d0c535b2b49d0202ec56b7efce1d850f");
}

BB_TEST(tx_sign_digest_ignores_existing_input_scripts) {
    CTransaction tx = MakeVectorTx();
    CScript sub = MakePayToKeyHash(FilledKeyId(0x11));
    uint256 before = SignatureHash(sub, tx, 0, SIGHASH_ALL);

    tx.m_vin[0].m_scriptSig = CScript().PushInt(11);
    tx.m_vin[1].m_scriptSig = CScript().PushInt(12);
    BB_CHECK(SignatureHash(sub, tx, 0, SIGHASH_ALL) == before);

    // The sub-script itself is part of the digest.
    CScript other = MakePayToKeyHash(FilledKeyId(0x12));
    BB_CHECK(SignatureHash(other, tx, 0, SIGHASH_ALL) != before);
}

BB_TEST(tx_sign_digest_out_of_range) {
    CTransaction tx = MakeVectorTx();
    CScript sub = MakePayToKeyHash(FilledKeyId(0x11));
    BB_CHECK_EQUAL_STR(SignatureHash(sub, tx, 2, SIGHASH_ALL).GetHex(), HASH_ONE);
    BB_CHECK_EQUAL_STR(SignatureHash(sub, CTransaction(), 0, SIGHASH_ALL).GetHex(), HASH_ONE);

    // SIGHASH_SINGLE needs an output at the position of the input.
    tx.m_vout.resize(1);
    BB_CHECK_EQUAL_STR(SignatureHash(sub, tx, 1, SIGHASH_SINGLE).GetHex(), HASH_ONE);
    BB_CHECK(SignatureHash(sub, tx, 0, SIGHASH_SINGLE).GetHex() != HASH_ONE);
    BB_CHECK(SignatureHash(sub, tx, 1, SIGHASH_ALL).GetHex() != HASH_ONE);
}

BB_TEST(tx_sign_key_hash_round_trip) {
    CSignFixture f;
    BB_CHECK(f.m_key1.IsValid());
    BB_CHECK(f.m_key2.IsValid());
    BB_CHECK(f.SignAndVerify(0, SIGHASH_ALL));
    BB_CHECK(f.SignAndVerify(1, SIGHASH_ALL));
    BB_CHECK(f.Verifies(f.m_tx, 0));

    // The input script is the signature with its hash type, then the key.
    size_t pos = 0;
    int opcode = 0;
    ByteVec sig;
    ByteVec pubkey;
    const CScript& scriptSig = f.m_tx.m_vin[0].m_scriptSig;
    BB_CHECK(scriptSig.IsPushOnly());
    BB_CHECK(scriptSig.GetOp(pos, opcode, sig));
    BB_CHECK(scriptSig.GetOp(pos, opcode, pubkey));
    BB_CHECK(pos == scriptSig.Size());
    BB_CHECK(!sig.empty());
    BB_CHECK(!sig.empty() && sig[sig.size() - 1] == SIGHASH_ALL);
    BB_CHECK(pubkey == f.m_key1.GetPubKey().Raw());
}

BB_TEST(tx_sign_public_key_round_trip) {
    CSignFixture f;
    CScript payToKey = MakePayToPubKey(f.m_key1.GetPubKey());
    BB_CHECK(SignInput(f.m_store, payToKey, f.m_tx, 0, SIGHASH_ALL));
    int error = SCRIPT_OK;
    BB_CHECK(VerifyInput(payToKey, f.m_tx, 0, &error));

    // Only the signature is needed: the key is in the output itself.
    size_t pos = 0;
    int opcode = 0;
    ByteVec sig;
    const CScript& scriptSig = f.m_tx.m_vin[0].m_scriptSig;
    BB_CHECK(scriptSig.GetOp(pos, opcode, sig));
    BB_CHECK(pos == scriptSig.Size());

    // The same signature does not satisfy the script of the other key.
    BB_CHECK(!VerifyInput(MakePayToPubKey(f.m_key2.GetPubKey()), f.m_tx, 0, &error));
}

BB_TEST(tx_sign_wrong_output_script) {
    CSignFixture f;
    BB_CHECK(f.SignAndVerify(0, SIGHASH_ALL));
    int error = SCRIPT_OK;
    BB_CHECK(!VerifyInput(f.m_script2, f.m_tx, 0, &error));
    BB_CHECK(error != SCRIPT_OK);

    // A signature made for input 0 is not valid in input 1.
    CTransaction moved = f.m_tx;
    moved.m_vin[1].m_scriptSig = moved.m_vin[0].m_scriptSig;
    BB_CHECK(!VerifyInput(f.m_script1, moved, 1, &error));
}

BB_TEST(tx_sign_failures) {
    CSignFixture f;
    CBasicKeyStore emptyStore;
    BB_CHECK(!SignInput(emptyStore, f.m_script1, f.m_tx, 0, SIGHASH_ALL));
    BB_CHECK(f.m_tx.m_vin[0].m_scriptSig.Empty());

    // Input index past the end.
    BB_CHECK(!SignInput(f.m_store, f.m_script1, f.m_tx, 2, SIGHASH_ALL));
    int error = SCRIPT_OK;
    BB_CHECK(!VerifyInput(f.m_script1, f.m_tx, 2, &error));
    BB_CHECK(error != SCRIPT_OK);
    BB_CHECK(!VerifyInput(f.m_script1, f.m_tx, 2, NULL));

    // Output scripts without a known signing form.
    BB_CHECK(!SignInput(f.m_store, CScript().PushOp(OP_1), f.m_tx, 0, SIGHASH_ALL));
    BB_CHECK(!SignInput(f.m_store, CScript(), f.m_tx, 0, SIGHASH_ALL));
    BB_CHECK(!SignInput(f.m_store, MakeDataCarrier(ByteVec()), f.m_tx, 0, SIGHASH_ALL));

    // An unsigned input does not verify.
    BB_CHECK(!f.Verifies(f.m_tx, 0));
}

BB_TEST(tx_sign_commitment_all) {
    CSignFixture f;
    BB_CHECK(f.SignAndVerify(0, SIGHASH_ALL));

    CTransaction changed = f.m_tx;
    changed.m_vout[0].m_value += 1;
    BB_CHECK(!f.Verifies(changed, 0));

    changed = f.m_tx;
    changed.m_vout[1].m_scriptPubKey = MakePayToKeyHash(FilledKeyId(0x55));
    BB_CHECK(!f.Verifies(changed, 0));

    changed = f.m_tx;
    changed.m_vout.push_back(CTxOut(1, CScript()));
    BB_CHECK(!f.Verifies(changed, 0));

    changed = f.m_tx;
    changed.m_vin[1].m_sequence = 1;
    BB_CHECK(!f.Verifies(changed, 0));

    changed = f.m_tx;
    changed.m_vin[1].m_prevout.m_n = 4;
    BB_CHECK(!f.Verifies(changed, 0));

    changed = f.m_tx;
    changed.m_vin[0].m_prevout.m_n = 1;
    BB_CHECK(!f.Verifies(changed, 0));

    changed = f.m_tx;
    changed.m_lockTime = 1;
    BB_CHECK(!f.Verifies(changed, 0));

    changed = f.m_tx;
    changed.m_version = 2;
    BB_CHECK(!f.Verifies(changed, 0));

    // The input scripts of other inputs are never part of the digest.
    changed = f.m_tx;
    changed.m_vin[1].m_scriptSig = CScript().PushInt(5);
    BB_CHECK(f.Verifies(changed, 0));
}

BB_TEST(tx_sign_commitment_none) {
    CSignFixture f;
    BB_CHECK(f.SignAndVerify(0, SIGHASH_NONE));

    CTransaction changed = f.m_tx;
    changed.m_vout[0].m_value += 1;
    BB_CHECK(f.Verifies(changed, 0));

    changed = f.m_tx;
    changed.m_vout.clear();
    BB_CHECK(f.Verifies(changed, 0));

    changed = f.m_tx;
    changed.m_vin[1].m_sequence = 1;
    BB_CHECK(f.Verifies(changed, 0));

    // Which outputs are spent stays fixed, and so does the own sequence.
    changed = f.m_tx;
    changed.m_vin[1].m_prevout.m_n = 4;
    BB_CHECK(!f.Verifies(changed, 0));

    changed = f.m_tx;
    changed.m_vin[0].m_sequence = 1;
    BB_CHECK(!f.Verifies(changed, 0));

    changed = f.m_tx;
    changed.m_lockTime = 1;
    BB_CHECK(!f.Verifies(changed, 0));
}

BB_TEST(tx_sign_commitment_single_first_input) {
    CSignFixture f;
    BB_CHECK(f.SignAndVerify(0, SIGHASH_SINGLE));

    CTransaction changed = f.m_tx;
    changed.m_vout[0].m_value += 1;
    BB_CHECK(!f.Verifies(changed, 0));

    changed = f.m_tx;
    changed.m_vout[1].m_value += 1;
    BB_CHECK(f.Verifies(changed, 0));

    changed = f.m_tx;
    changed.m_vout.resize(1);
    BB_CHECK(f.Verifies(changed, 0));

    changed = f.m_tx;
    changed.m_vin[1].m_sequence = 1;
    BB_CHECK(f.Verifies(changed, 0));

    changed = f.m_tx;
    changed.m_vin[1].m_prevout.m_n = 4;
    BB_CHECK(!f.Verifies(changed, 0));
}

BB_TEST(tx_sign_commitment_single_second_input) {
    CSignFixture f;
    BB_CHECK(f.SignAndVerify(1, SIGHASH_SINGLE));

    // Outputs before the matching one are blanked in the digest.
    CTransaction changed = f.m_tx;
    changed.m_vout[0].m_value += 1;
    changed.m_vout[0].m_scriptPubKey = CScript();
    BB_CHECK(f.Verifies(changed, 1));

    changed = f.m_tx;
    changed.m_vout[1].m_value += 1;
    BB_CHECK(!f.Verifies(changed, 1));

    changed = f.m_tx;
    changed.m_vout.push_back(CTxOut(900, MakePayToKeyHash(FilledKeyId(0x66))));
    BB_CHECK(f.Verifies(changed, 1));

    // Without an output at the position of the input nothing verifies.
    changed = f.m_tx;
    changed.m_vout.resize(1);
    BB_CHECK(!f.Verifies(changed, 1));

    changed = f.m_tx;
    changed.m_vin[0].m_sequence = 9;
    BB_CHECK(f.Verifies(changed, 1));
}

BB_TEST(tx_sign_commitment_anyone_can_pay) {
    CSignFixture f;
    BB_CHECK(f.SignAndVerify(0, SIGHASH_ALL | SIGHASH_ANYONECANPAY));

    // Inputs may be appended, altered or dropped behind the signed one.
    CTransaction changed = f.m_tx;
    changed.m_vin.push_back(CTxIn(COutPoint(uint256(102), 0)));
    BB_CHECK(f.Verifies(changed, 0));

    changed = f.m_tx;
    changed.m_vin[1].m_prevout.m_n = 4;
    changed.m_vin[1].m_sequence = 1;
    BB_CHECK(f.Verifies(changed, 0));

    changed = f.m_tx;
    changed.m_vin.resize(1);
    BB_CHECK(f.Verifies(changed, 0));

    // The outputs and the own input stay committed.
    changed = f.m_tx;
    changed.m_vout[1].m_value += 1;
    BB_CHECK(!f.Verifies(changed, 0));

    changed = f.m_tx;
    changed.m_vin[0].m_sequence = 1;
    BB_CHECK(!f.Verifies(changed, 0));

    changed = f.m_tx;
    changed.m_vin[0].m_prevout.m_n = 1;
    BB_CHECK(!f.Verifies(changed, 0));
}

BB_TEST(tx_sign_hash_type_is_part_of_signature) {
    CSignFixture f;
    BB_CHECK(f.SignAndVerify(0, SIGHASH_ALL));

    // Relabel the signature as SIGHASH_NONE: the digest no longer matches.
    size_t pos = 0;
    int opcode = 0;
    ByteVec sig;
    ByteVec pubkey;
    BB_CHECK(f.m_tx.m_vin[0].m_scriptSig.GetOp(pos, opcode, sig));
    BB_CHECK(f.m_tx.m_vin[0].m_scriptSig.GetOp(pos, opcode, pubkey));
    BB_CHECK(!sig.empty());
    if (!sig.empty()) {
        sig[sig.size() - 1] = SIGHASH_NONE;
    }
    CTransaction changed = f.m_tx;
    changed.m_vin[0].m_scriptSig = CScript().PushData(sig).PushData(pubkey);
    BB_CHECK(!f.Verifies(changed, 0));
}

BB_TEST(tx_sign_checker_direct) {
    CSignFixture f;
    BB_CHECK(f.SignAndVerify(0, SIGHASH_ALL));
    size_t pos = 0;
    int opcode = 0;
    ByteVec sig;
    ByteVec pubkey;
    BB_CHECK(f.m_tx.m_vin[0].m_scriptSig.GetOp(pos, opcode, sig));
    BB_CHECK(f.m_tx.m_vin[0].m_scriptSig.GetOp(pos, opcode, pubkey));

    CTransactionSignatureChecker checker(&f.m_tx, 0);
    BB_CHECK(checker.CheckSig(sig, pubkey, f.m_script1));

    // Empty signature, malformed key, other sub-script, other input.
    BB_CHECK(!checker.CheckSig(ByteVec(), pubkey, f.m_script1));
    BB_CHECK(!checker.CheckSig(sig, ByteVec(), f.m_script1));
    BB_CHECK(!checker.CheckSig(sig, ByteVec(PUBKEY_SIZE - 1, 0x02), f.m_script1));
    BB_CHECK(!checker.CheckSig(sig, f.m_key2.GetPubKey().Raw(), f.m_script1));
    BB_CHECK(!checker.CheckSig(sig, pubkey, f.m_script2));
    BB_CHECK(!checker.CheckSig(ByteVec(1, (unsigned char)SIGHASH_ALL), pubkey, f.m_script1));

    CTransactionSignatureChecker otherInput(&f.m_tx, 1);
    BB_CHECK(!otherInput.CheckSig(sig, pubkey, f.m_script1));
    CTransactionSignatureChecker pastEnd(&f.m_tx, 2);
    BB_CHECK(!pastEnd.CheckSig(sig, pubkey, f.m_script1));
}
// relax Berkeley DB cursor scope
// harden OpenSSL RAND seeding
// simplify amount formatting
// harden checkqueue batching during reindex
// reorder compact block fill
// refactor tx relay filter for older peers
