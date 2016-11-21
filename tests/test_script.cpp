#include "harness.h"

#include <string.h>

#include <string>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "core_limits.h"
#include "core_amount.h"
#include "encoding_hex.h"
#include "crypto_sha256.h"
#include "crypto_sha256d.h"
#include "crypto_hash160.h"
#include "crypto_key.h"
#include "crypto_pubkey.h"
#include "keystore_basic.h"
#include "script_opcodes.h"
#include "script_script.h"
#include "script_standard.h"
#include "script_signature_checker.h"
#include "script_interpreter.h"
#include "tx_outpoint.h"
#include "tx_inout.h"
#include "tx_transaction.h"
#include "tx_sign.h"

// The script interpreter together with real keys and real transaction
// signatures: pay-to-key-hash, pay-to-public-key and multi-signature
// outputs spent end to end.

namespace {

const char* const SECRET_A_KEY_ID_HEX = "587c9bfc87a837a056f716c2f9de891adbc46c90";
const unsigned char SECRET_B_FILL = 0x11;
const unsigned char SECRET_C_FILL = 0x22;
const int64 SPEND_VALUE = 39 * COIN;
const uint32 PREV_INDEX = 1;

CKey KeyA() {
    ByteVec secret;
    for (unsigned int i = 1; i <= SECRET_SIZE; ++i) {
        secret.push_back((unsigned char)i);
    }
    CKey key;
    key.SetSecret(secret);
    return key;
}

CKey KeyFilled(unsigned char fill) {
    CKey key;
    key.SetSecret(ByteVec(SECRET_SIZE, fill));
    return key;
}

// A transaction with one input that spends output PREV_INDEX of a made-up
// earlier transaction and pays to the given key identifier.
CTransaction SpendingTx(const uint160& payTo) {
    CTransaction tx;
    tx.m_version = TX_CURRENT_VERSION;
    tx.m_lockTime = 0;
    const char* tag = "earlier transaction";
    uint256 prevHash = Hash256((const unsigned char*)tag, strlen(tag));
    tx.m_vin.push_back(CTxIn(COutPoint(prevHash, PREV_INDEX), CScript(), SEQUENCE_FINAL));
    tx.m_vout.push_back(CTxOut(SPEND_VALUE, MakePayToKeyHash(payTo)));
    return tx;
}

// DER signature of the key over input 0 followed by the hash type byte.
ByteVec SignFor(const CKey& key, const CScript& subscript, const CTransaction& tx,
                int hashType) {
    ByteVec sig;
    uint256 hash = SignatureHash(subscript, tx, 0, hashType);
    if (!key.Sign(hash, sig)) {
        sig.clear();
        return sig;
    }
    sig.push_back((unsigned char)hashType);
    return sig;
}

// Splits a script into its operations; false when it does not decode.
bool Decode(const CScript& script, std::vector<int>& opcodes, std::vector<ByteVec>& pushes) {
    size_t pos = 0;
    int opcode = 0;
    ByteVec data;
    while (pos < script.Size()) {
        if (!script.GetOp(pos, opcode, data)) {
            return false;
        }
        opcodes.push_back(opcode);
        pushes.push_back(data);
    }
    return true;
}

bool RunPlain(const CScript& script, ScriptStack& stack, int* error) {
    CNullSignatureChecker checker;
    return EvalScript(stack, script, checker, error);
}

} // namespace

BB_TEST(top_script_key_hash_script_bytes) {
    CKey key = KeyA();
    uint160 keyId = key.GetPubKey().GetId();
    CScript script = MakePayToKeyHash(keyId);

    // OP_DUP OP_HASH160 <20 bytes> OP_EQUALVERIFY OP_CHECKSIG in our
    // numbering.
    BB_CHECK_EQUAL_STR(HexEncode(script.Bytes()),
                       std::string("70b214") + SECRET_A_KEY_ID_HEX + "81b4");

    uint160 matched;
    BB_CHECK(MatchPayToKeyHash(script, matched));
    BB_CHECK(matched == keyId);
    BB_CHECK(ClassifyScript(script) == SCRIPT_KIND_KEYHASH);
    uint160 extracted;
    BB_CHECK(ExtractKeyId(script, extracted));
    BB_CHECK(extracted == keyId);
    BB_CHECK(!IsUnspendable(script));
    BB_CHECK(script.CountSigOps() == 1);
    BB_CHECK(!script.IsPushOnly());

    CScript byHand;
    byHand.PushOp(OP_DUP).PushOp(OP_HASH160).PushData(keyId.begin(), keyId.size());
    byHand.PushOp(OP_EQUALVERIFY).PushOp(OP_CHECKSIG);
    BB_CHECK(byHand == script);

    // One byte less or more is another kind of script.
    ByteVec bytes = script.Bytes();
    ByteVec shorter(bytes.begin(), bytes.end() - 1);
    BB_CHECK(!MatchPayToKeyHash(CScript(shorter), matched));
    ByteVec longer = bytes;
    longer.push_back((unsigned char)OP_NOP);
    BB_CHECK(!MatchPayToKeyHash(CScript(longer), matched));
    BB_CHECK(ClassifyScript(CScript(longer)) == SCRIPT_KIND_NONSTANDARD);
}

BB_TEST(top_script_key_hash_end_to_end) {
    CKey key = KeyA();
    CPubKey pubkey = key.GetPubKey();
    uint160 keyId = pubkey.GetId();
    CScript prevScript = MakePayToKeyHash(keyId);

    CBasicKeyStore store;
    BB_CHECK(store.AddKey(key));

    CTransaction tx = SpendingTx(KeyFilled(SECRET_B_FILL).GetPubKey().GetId());
    BB_CHECK(SignInput(store, prevScript, tx, 0, SIGHASH_ALL));

    // The input script is <signature + hash type> <public key>.
    const CScript& scriptSig = tx.m_vin[0].m_scriptSig;
    BB_CHECK(scriptSig.IsPushOnly());
    std::vector<int> opcodes;
    std::vector<ByteVec> pushes;
    BB_CHECK(Decode(scriptSig, opcodes, pushes));
    BB_CHECK(pushes.size() == 2);
    if (pushes.size() == 2) {
        BB_CHECK(!pushes[0].empty());
        if (!pushes[0].empty()) {
            BB_CHECK(pushes[0][pushes[0].size() - 1] == SIGHASH_ALL);
            ByteVec der(pushes[0].begin(), pushes[0].end() - 1);
            BB_CHECK(pubkey.Verify(SignatureHash(prevScript, tx, 0, SIGHASH_ALL), der));
        }
        BB_CHECK(pushes[1] == pubkey.Raw());
    }

    int error = SCRIPT_OK;
    CTransactionSignatureChecker checker(&tx, 0);
    BB_CHECK(VerifyScript(scriptSig, prevScript, checker, &error));
    BB_CHECK(VerifyInput(prevScript, tx, 0, &error));

    // Without a transaction the signature cannot be checked.
    CNullSignatureChecker nullChecker;
    BB_CHECK(!VerifyScript(scriptSig, prevScript, nullChecker, &error));
    BB_CHECK(error != SCRIPT_OK);

    // The same input script does not satisfy an output of another key.
    CScript otherPrev = MakePayToKeyHash(KeyFilled(SECRET_C_FILL).GetPubKey().GetId());
    BB_CHECK(!VerifyScript(scriptSig, otherPrev, checker, &error));
    BB_CHECK(error == SCRIPT_ERR_EQUALVERIFY);

    // Evaluating only the input script leaves its two pushes on the stack.
    ScriptStack stack;
    BB_CHECK(EvalScript(stack, scriptSig, checker, &error));
    BB_CHECK(stack.size() == 2);
}

BB_TEST(top_script_key_hash_wrong_signer) {
    CKey owner = KeyA();
    CKey thief = KeyFilled(SECRET_B_FILL);
    CScript prevScript = MakePayToKeyHash(owner.GetPubKey().GetId());
    CTransaction tx = SpendingTx(thief.GetPubKey().GetId());
    CTransactionSignatureChecker checker(&tx, 0);
    int error = SCRIPT_OK;

    // Right public key, signature made by another key.
    ByteVec forged = SignFor(thief, prevScript, tx, SIGHASH_ALL);
    BB_CHECK(!forged.empty());
    CScript forgedSig;
    forgedSig.PushData(forged).PushData(owner.GetPubKey().Raw());
    BB_CHECK(!VerifyScript(forgedSig, prevScript, checker, &error));
    BB_CHECK(error == SCRIPT_ERR_EVAL_FALSE);

    // Signature and public key of the other key: the key hash differs.
    CScript thiefSig;
    thiefSig.PushData(forged).PushData(thief.GetPubKey().Raw());
    BB_CHECK(!VerifyScript(thiefSig, prevScript, checker, &error));
    BB_CHECK(error == SCRIPT_ERR_EQUALVERIFY);

    // The honest signature works, and stops working once the transaction
    // it commits to changes.
    ByteVec honest = SignFor(owner, prevScript, tx, SIGHASH_ALL);
    CScript honestSig;
    honestSig.PushData(honest).PushData(owner.GetPubKey().Raw());
    BB_CHECK(VerifyScript(honestSig, prevScript, checker, &error));
    tx.m_vout[0].m_value -= 1;
    BB_CHECK(!VerifyScript(honestSig, prevScript, checker, &error));
    tx.m_vout[0].m_value += 1;
    BB_CHECK(VerifyScript(honestSig, prevScript, checker, &error));

    // An empty signature is a plain false, not a failure of the script
    // machinery.
    CScript emptySig;
    emptySig.PushData(ByteVec()).PushData(owner.GetPubKey().Raw());
    BB_CHECK(!VerifyScript(emptySig, prevScript, checker, &error));
    BB_CHECK(error == SCRIPT_ERR_EVAL_FALSE);

    // Only one push: the output script runs out of stack.
    CScript onePush;
    onePush.PushData(honest);
    BB_CHECK(!VerifyScript(onePush, prevScript, checker, &error));
    BB_CHECK(error != SCRIPT_OK);
}

BB_TEST(top_script_input_must_be_push_only) {
    CKey key = KeyA();
    CScript prevScript = MakePayToKeyHash(key.GetPubKey().GetId());
    CTransaction tx = SpendingTx(key.GetPubKey().GetId());
    CTransactionSignatureChecker checker(&tx, 0);

    ByteVec sig = SignFor(key, prevScript, tx, SIGHASH_ALL);
    CScript scriptSig;
    scriptSig.PushData(sig).PushData(key.GetPubKey().Raw());
    int error = SCRIPT_OK;
    BB_CHECK(VerifyScript(scriptSig, prevScript, checker, &error));

    // The same two values produced with an operation in between.
    CScript withOp;
    withOp.PushData(sig).PushOp(OP_NOP).PushData(key.GetPubKey().Raw());
    BB_CHECK(!withOp.IsPushOnly());
    BB_CHECK(!VerifyScript(withOp, prevScript, checker, &error));
    BB_CHECK(error == SCRIPT_ERR_SIG_PUSHONLY);
}

BB_TEST(top_script_pay_to_pubkey_end_to_end) {
    CKey key = KeyA();
    CPubKey pubkey = key.GetPubKey();
    CScript prevScript = MakePayToPubKey(pubkey);

    BB_CHECK(prevScript.Size() == 1 + PUBKEY_SIZE + 1);
    BB_CHECK(ClassifyScript(prevScript) == SCRIPT_KIND_PUBKEY);
    CPubKey matched;
    BB_CHECK(MatchPayToPubKey(prevScript, matched));
    BB_CHECK(matched == pubkey);
    uint160 keyId;
    BB_CHECK(ExtractKeyId(prevScript, keyId));
    BB_CHECK(keyId == pubkey.GetId());

    CBasicKeyStore store;
    BB_CHECK(store.AddKey(key));
    CTransaction tx = SpendingTx(pubkey.GetId());
    BB_CHECK(SignInput(store, prevScript, tx, 0, SIGHASH_ALL));

    std::vector<int> opcodes;
    std::vector<ByteVec> pushes;
    BB_CHECK(Decode(tx.m_vin[0].m_scriptSig, opcodes, pushes));
    BB_CHECK(pushes.size() == 1);

    int error = SCRIPT_OK;
    BB_CHECK(VerifyInput(prevScript, tx, 0, &error));

    // A store without the key cannot sign.
    CBasicKeyStore emptyStore;
    CTransaction unsignedTx = SpendingTx(pubkey.GetId());
    BB_CHECK(!SignInput(emptyStore, prevScript, unsignedTx, 0, SIGHASH_ALL));
    BB_CHECK(!VerifyInput(prevScript, unsignedTx, 0, &error));
}

BB_TEST(top_script_multisig_two_of_three) {
    CKey keyA = KeyA();
    CKey keyB = KeyFilled(SECRET_B_FILL);
    CKey keyC = KeyFilled(SECRET_C_FILL);

    CScript prevScript;
    prevScript.PushOp(OP_2);
    prevScript.PushData(keyA.GetPubKey().Raw());
    prevScript.PushData(keyB.GetPubKey().Raw());
    prevScript.PushData(keyC.GetPubKey().Raw());
    prevScript.PushOp(OP_3).PushOp(OP_CHECKMULTISIG);
    BB_CHECK(prevScript.CountSigOps() == MAX_MULTISIG_KEYS);

    CTransaction tx = SpendingTx(keyA.GetPubKey().GetId());
    CTransactionSignatureChecker checker(&tx, 0);
    ByteVec sigA = SignFor(keyA, prevScript, tx, SIGHASH_ALL);
    ByteVec sigB = SignFor(keyB, prevScript, tx, SIGHASH_ALL);
    ByteVec sigC = SignFor(keyC, prevScript, tx, SIGHASH_ALL);
    int error = SCRIPT_OK;

    // Any two signatures in key order satisfy the script.
    CScript sigAB;
    sigAB.PushData(sigA).PushData(sigB);
    BB_CHECK(VerifyScript(sigAB, prevScript, checker, &error));
    CScript sigAC;
    sigAC.PushData(sigA).PushData(sigC);
    BB_CHECK(VerifyScript(sigAC, prevScript, checker, &error));
    CScript sigBC;
    sigBC.PushData(sigB).PushData(sigC);
    BB_CHECK(VerifyScript(sigBC, prevScript, checker, &error));

    // Out of key order, or the same signature twice, does not.
    CScript sigCA;
    sigCA.PushData(sigC).PushData(sigA);
    BB_CHECK(!VerifyScript(sigCA, prevScript, checker, &error));
    BB_CHECK(error == SCRIPT_ERR_EVAL_FALSE);
    CScript sigAA;
    sigAA.PushData(sigA).PushData(sigA);
    BB_CHECK(!VerifyScript(sigAA, prevScript, checker, &error));

    // One signature is not enough: the operation runs out of stack.
    CScript sigOnlyA;
    sigOnlyA.PushData(sigA);
    BB_CHECK(!VerifyScript(sigOnlyA, prevScript, checker, &error));
    BB_CHECK(error != SCRIPT_OK);
}

BB_TEST(top_script_hash_operations_match_crypto) {
    const char* text = "abc";
    ByteVec data(text, text + strlen(text));
    unsigned char sha[SHA256_OUTPUT_SIZE];
    Sha256(&data[0], data.size(), sha);
    uint160 h160 = Hash160(data);
    uint256 h256 = Hash256(data);

    int error = SCRIPT_OK;
    ScriptStack stack;
    CScript shaScript;
    shaScript.PushData(data).PushOp(OP_SHA256).PushData(sha, sizeof(sha)).PushOp(OP_EQUAL);
    BB_CHECK(RunPlain(shaScript, stack, &error));
    BB_CHECK(stack.size() == 1 && CastToBool(stack[stack.size() - 1]));

    stack.clear();
    CScript h160Script;
    h160Script.PushData(data).PushOp(OP_HASH160);
    h160Script.PushData(h160.begin(), h160.size()).PushOp(OP_EQUALVERIFY).PushOp(OP_1);
    BB_CHECK(RunPlain(h160Script, stack, &error));
    BB_CHECK(stack.size() == 1 && CastToBool(stack[stack.size() - 1]));

    stack.clear();
    CScript h256Script;
    h256Script.PushData(data).PushOp(OP_HASH256);
    h256Script.PushData(h256.begin(), h256.size()).PushOp(OP_EQUAL);
    BB_CHECK(RunPlain(h256Script, stack, &error));
    BB_CHECK(stack.size() == 1 && CastToBool(stack[stack.size() - 1]));

    // A wrong digest leaves false and fails the verifying form.
    stack.clear();
    CScript wrong;
    wrong.PushData(data).PushOp(OP_HASH160);
    wrong.PushData(ByteVec(uint160::WIDTH, 0)).PushOp(OP_EQUALVERIFY);
    BB_CHECK(!RunPlain(wrong, stack, &error));
    BB_CHECK(error == SCRIPT_ERR_EQUALVERIFY);
}

BB_TEST(top_script_plain_evaluation) {
    int error = SCRIPT_OK;
    ScriptStack stack;

    CScript sum;
    sum.PushInt(2).PushInt(3).PushOp(OP_ADD).PushInt(5).PushOp(OP_NUMEQUAL);
    BB_CHECK(RunPlain(sum, stack, &error));
    BB_CHECK(stack.size() == 1 && CastToBool(stack[0]));

    // The branch not taken is skipped.
    stack.clear();
    CScript branch;
    branch.PushInt(0).PushOp(OP_IF).PushInt(7).PushOp(OP_ELSE).PushInt(9).PushOp(OP_ENDIF);
    BB_CHECK(RunPlain(branch, stack, &error));
    BB_CHECK(stack.size() == 1);
    if (stack.size() == 1) {
        BB_CHECK_EQUAL_STR(HexEncode(stack[0]), "09");
    }

    stack.clear();
    CScript open;
    open.PushInt(1).PushOp(OP_IF).PushInt(1);
    BB_CHECK(!RunPlain(open, stack, &error));
    BB_CHECK(error == SCRIPT_ERR_UNBALANCED_CONDITIONAL);

    stack.clear();
    CScript underflow;
    underflow.PushInt(1).PushOp(OP_ADD);
    BB_CHECK(!RunPlain(underflow, stack, &error));
    BB_CHECK(error == SCRIPT_ERR_STACK_UNDERFLOW);

    stack.clear();
    CScript carrier = MakeDataCarrier(ByteVec(4, 0xab));
    BB_CHECK(IsUnspendable(carrier));
    BB_CHECK(ClassifyScript(carrier) == SCRIPT_KIND_DATA);
    BB_CHECK(!RunPlain(carrier, stack, &error));
    BB_CHECK(error == SCRIPT_ERR_OP_RETURN);

    // A push cut short by the end of the script.
    stack.clear();
    ByteVec cut;
    cut.push_back(5);
    cut.push_back(1);
    BB_CHECK(!RunPlain(CScript(cut), stack, &error));
    BB_CHECK(error == SCRIPT_ERR_TRUNCATED);

    // An output script that leaves nothing, or false, does not verify.
    CNullSignatureChecker checker;
    CScript nothing;
    BB_CHECK(!VerifyScript(nothing, nothing, checker, &error));
    CScript pushFalse;
    pushFalse.PushInt(0);
    BB_CHECK(!VerifyScript(nothing, pushFalse, checker, &error));
    BB_CHECK(error == SCRIPT_ERR_EVAL_FALSE);
    CScript pushTrue;
    pushTrue.PushInt(1);
    BB_CHECK(VerifyScript(nothing, pushTrue, checker, &error));
}

BB_TEST(top_script_size_limits) {
    int error = SCRIPT_OK;
    ScriptStack stack;

    // An element of the maximum size is fine, one byte more is not.
    CScript atLimit;
    atLimit.PushData(ByteVec(MAX_SCRIPT_ELEMENT_SIZE, 1));
    BB_CHECK(RunPlain(atLimit, stack, &error));
    stack.clear();
    CScript overLimit;
    overLimit.PushData(ByteVec(MAX_SCRIPT_ELEMENT_SIZE + 1, 1));
    BB_CHECK(!RunPlain(overLimit, stack, &error));
    BB_CHECK(error == SCRIPT_ERR_PUSH_SIZE);

    // Operation count: exactly the maximum passes, one more fails.
    stack.clear();
    CScript opsAtLimit;
    for (uint32 i = 0; i < MAX_SCRIPT_OPS; ++i) {
        opsAtLimit.PushOp(OP_NOP);
    }
    BB_CHECK(RunPlain(opsAtLimit, stack, &error));
    stack.clear();
    CScript opsOver = opsAtLimit;
    opsOver.PushOp(OP_NOP);
    BB_CHECK(!RunPlain(opsOver, stack, &error));
    BB_CHECK(error == SCRIPT_ERR_OP_COUNT);

    // Stack depth: constants do not count as operations, so the depth
    // limit is what stops this script.
    stack.clear();
    CScript deep;
    for (uint32 i = 0; i < MAX_SCRIPT_STACK_DEPTH; ++i) {
        deep.PushInt(1);
    }
    BB_CHECK(RunPlain(deep, stack, &error));
    BB_CHECK(stack.size() == MAX_SCRIPT_STACK_DEPTH);
    stack.clear();
    CScript tooDeep = deep;
    tooDeep.PushInt(1);
    BB_CHECK(!RunPlain(tooDeep, stack, &error));
    BB_CHECK(error == SCRIPT_ERR_STACK_SIZE);

    // Whole script size.
    stack.clear();
    ByteVec big(MAX_SCRIPT_SIZE + 1, (unsigned char)OP_1);
    BB_CHECK(!RunPlain(CScript(big), stack, &error));
    BB_CHECK(error == SCRIPT_ERR_SCRIPT_SIZE);
}
// inline orphan block handling during reindex
// optimize bloom filter sizing
// consolidate version message parse
