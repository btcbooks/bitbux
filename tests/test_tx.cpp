#include "harness.h"

#include <string.h>

#include <string>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "core_limits.h"
#include "core_amount.h"
#include "core_chain_params.h"
#include "core_data_stream.h"
#include "core_serialize.h"
#include "encoding_hex.h"
#include "crypto_sha256d.h"
#include "crypto_key.h"
#include "crypto_pubkey.h"
#include "keystore_basic.h"
#include "script_opcodes.h"
#include "script_script.h"
#include "script_standard.h"
#include "script_interpreter.h"
#include "tx_outpoint.h"
#include "tx_inout.h"
#include "tx_transaction.h"
#include "tx_check.h"
#include "tx_sign.h"
#include "tx_fee.h"

// Transactions across modules: the first coinbase of the ledger, a
// transaction signed by the reference implementation, and building,
// signing, verifying and tampering with our own.

namespace {

// Wire form and hash of the coinbase of the first block, as computed by
// the reference implementation of the formats.
const char* const GENESIS_COINBASE_HEX =
    "01000000"
    "01"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "ffffffff"
    "3a"
    "39426974627578206c6564676572206f70656e733a20706f737461676520666f"
    "722061206c65747465722c206120706167652c20612066696c65"
    "ffffffff"
    "01"
    "00286bee00000000"
    "0166"
    "00000000";
const char* const GENESIS_COINBASE_HASH_HEX =
    "c7965c558a42b30f974ca2a6a4af2c0119a89aeec1b1493b762dc7afc1f8f9de";
const unsigned int GENESIS_COINBASE_SIZE = 119;

// A transaction signed outside this code base: one input spending output 1
// of REFERENCE_PREV_HASH (a key hash output of the key with secret
// 01 02 .. 20), two key hash outputs of 30 bux and 9.99 bux.
const char* const REFERENCE_PREV_SCRIPT_HEX =
    "70b214587c9bfc87a837a056f716c2f9de891adbc46c9081b4";
const char* const REFERENCE_PREV_HASH_HEX =
    "f7217973eebed714ea6fd6fb042bbcc0f2fdecb838df0713dc841c23ef4cf02c";
const char* const REFERENCE_TX_HEX =
    "01000000"
    "01"
    "2cf04cef231c84dc1307df38b8ecfdf2c0bc2b04fbd66fea14d7beee737921f7"
    "01000000"
    "6a"
    "47"
    "304402204cf4fde51a98cec241b7a593c9101f25448ddfb4e336b8f4844095ae"
    "ca71a1ee02200640211b2f7a69252b4b6c483f3eeb5c031a5d978f78b9cca3d1"
    "bb356bd0284e"
    "01"
    "21"
    "0284bf7562262bbd6940085748f3be6afa52ae317155181ece31b66351ccffa4b0"
    "ffffffff"
    "02"
    "005ed0b200000000"
    "1970b214fc7250a211deddc70ee5a2738de5f07817351cef81b4"
    "c0878b3b00000000"
    "1970b214587c9bfc87a837a056f716c2f9de891adbc46c9081b4"
    "00000000";
const char* const REFERENCE_TX_HASH_HEX =
    "db84e7bc532e40182a84315b0e034141f9fd6471133edbbb46a34b5d388f56bd";
const char* const REFERENCE_SIGHASH_HEX =
    "b639ca25aed273135a71715b441e55f88ad870acf65f13a681eaca31c7587f71";
const unsigned int REFERENCE_TX_SIZE = 225;
const int64 REFERENCE_OUT0_VALUE = 30 * COIN;
const int64 REFERENCE_OUT1_VALUE = 9 * COIN + 99 * CENT;

const unsigned char SECRET_B_FILL = 0x11;
const unsigned char SECRET_C_FILL = 0x22;
const int64 INPUT_VALUE = 10 * COIN;

ByteVec FromHex(const char* hex) {
    ByteVec out;
    HexDecode(hex, out);
    return out;
}

bool TxFromHex(const char* hex, CTransaction& tx) {
    ByteVec bytes = FromHex(hex);
    CDataStream s(bytes);
    s >> tx;
    return s.Good() && s.Empty();
}

std::string TxToHex(const CTransaction& tx) {
    CDataStream s;
    s << tx;
    return HexEncode(s.ToVector());
}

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

uint256 TagHash(const char* tag) {
    return Hash256((const unsigned char*)tag, strlen(tag));
}

// Two inputs owned by two different keys, two outputs.
CTransaction TwoInputTx(const CKey& first, const CKey& second) {
    CTransaction tx;
    tx.m_version = TX_CURRENT_VERSION;
    tx.m_lockTime = 0;
    tx.m_vin.push_back(CTxIn(COutPoint(TagHash("funding one"), 0), CScript(), SEQUENCE_FINAL));
    tx.m_vin.push_back(CTxIn(COutPoint(TagHash("funding two"), 3), CScript(), SEQUENCE_FINAL));
    tx.m_vout.push_back(CTxOut(INPUT_VALUE, MakePayToKeyHash(second.GetPubKey().GetId())));
    tx.m_vout.push_back(CTxOut(INPUT_VALUE - CENT, MakePayToKeyHash(first.GetPubKey().GetId())));
    return tx;
}

CTransaction CoinbaseWithScript(const CScript& scriptSig) {
    CTransaction tx;
    tx.m_version = TX_CURRENT_VERSION;
    tx.m_lockTime = 0;
    COutPoint none;
    none.SetNull();
    tx.m_vin.push_back(CTxIn(none, scriptSig, SEQUENCE_FINAL));
    tx.m_vout.push_back(CTxOut(COIN, CScript().PushOp(OP_1)));
    return tx;
}

} // namespace

BB_TEST(top_tx_genesis_coinbase_bytes_and_hash) {
    const CChainParams& params = ParamsFor(NETWORK_MAIN);

    // Built from the parameters exactly as the first block prescribes.
    CTransaction tx;
    tx.m_version = 1;
    tx.m_lockTime = 0;
    COutPoint none;
    none.SetNull();
    CScript message;
    message.PushData((const unsigned char*)params.m_genesisMessage,
                     strlen(params.m_genesisMessage));
    tx.m_vin.push_back(CTxIn(none, message, SEQUENCE_FINAL));
    tx.m_vout.push_back(CTxOut(params.m_initialSubsidy, CScript().PushOp(OP_RETURN)));

    BB_CHECK_EQUAL_STR(TxToHex(tx), GENESIS_COINBASE_HEX);
    BB_CHECK_EQUAL_STR(tx.GetHash().GetHex(), GENESIS_COINBASE_HASH_HEX);
    BB_CHECK_EQUAL_STR(tx.GetHash().GetHex(), params.m_genesisMerkleHex);
    BB_CHECK(tx.GetSerializeSize() == GENESIS_COINBASE_SIZE);
    BB_CHECK(tx.IsCoinBase());
    BB_CHECK(tx.GetValueOut() == 40 * COIN);
    BB_CHECK(IsUnspendable(tx.m_vout[0].m_scriptPubKey));

    std::string reason;
    BB_CHECK(CheckTransaction(tx, &reason));

    // Parsed from the bytes it is the same transaction.
    CTransaction parsed;
    BB_CHECK(TxFromHex(GENESIS_COINBASE_HEX, parsed));
    BB_CHECK(parsed == tx);
    BB_CHECK(parsed.GetHash() == tx.GetHash());
    BB_CHECK(parsed.m_vin.size() == 1);
    BB_CHECK(parsed.m_vin[0].m_prevout.IsNull());
    BB_CHECK(parsed.m_vin[0].m_prevout.m_n == OUTPOINT_NULL_INDEX);

    // Both networks share the first transaction.
    BB_CHECK_EQUAL_STR(std::string(ParamsFor(NETWORK_REGNET).m_genesisMerkleHex),
                       GENESIS_COINBASE_HASH_HEX);
}

BB_TEST(top_tx_reference_signed_vector) {
    CTransaction tx;
    BB_CHECK(TxFromHex(REFERENCE_TX_HEX, tx));
    BB_CHECK_EQUAL_STR(TxToHex(tx), REFERENCE_TX_HEX);
    BB_CHECK_EQUAL_STR(tx.GetHash().GetHex(), REFERENCE_TX_HASH_HEX);
    BB_CHECK(tx.GetSerializeSize() == REFERENCE_TX_SIZE);
    BB_CHECK(!tx.IsCoinBase());
    BB_CHECK(tx.m_vin.size() == 1);
    BB_CHECK(tx.m_vout.size() == 2);
    if (tx.m_vin.size() != 1 || tx.m_vout.size() != 2) {
        return;
    }
    BB_CHECK_EQUAL_STR(tx.m_vin[0].m_prevout.m_hash.GetHex(), REFERENCE_PREV_HASH_HEX);
    BB_CHECK(tx.m_vin[0].m_prevout.m_n == 1);
    BB_CHECK(tx.m_vout[0].m_value == REFERENCE_OUT0_VALUE);
    BB_CHECK(tx.m_vout[1].m_value == REFERENCE_OUT1_VALUE);
    BB_CHECK(tx.GetValueOut() == REFERENCE_OUT0_VALUE + REFERENCE_OUT1_VALUE);

    CScript prevScript(FromHex(REFERENCE_PREV_SCRIPT_HEX));
    BB_CHECK(prevScript == MakePayToKeyHash(KeyA().GetPubKey().GetId()));

    // The digest the foreign signer signed, and its signature.
    BB_CHECK_EQUAL_STR(SignatureHash(prevScript, tx, 0, SIGHASH_ALL).GetHex(),
                       REFERENCE_SIGHASH_HEX);
    int error = SCRIPT_OK;
    BB_CHECK(VerifyInput(prevScript, tx, 0, &error));

    std::string reason;
    BB_CHECK(CheckTransaction(tx, &reason));
    BB_CHECK(IsStandardTransaction(tx, &reason));

    // Any change to what the signature commits to invalidates it.
    CTransaction changedValue = tx;
    changedValue.m_vout[0].m_value += 1;
    BB_CHECK(!VerifyInput(prevScript, changedValue, 0, &error));

    CTransaction changedScript = tx;
    changedScript.m_vout[1].m_scriptPubKey = tx.m_vout[0].m_scriptPubKey;
    BB_CHECK(!VerifyInput(prevScript, changedScript, 0, &error));

    CTransaction changedPrev = tx;
    changedPrev.m_vin[0].m_prevout.m_n = 0;
    BB_CHECK(!VerifyInput(prevScript, changedPrev, 0, &error));

    CTransaction changedLock = tx;
    changedLock.m_lockTime = 1;
    BB_CHECK(!VerifyInput(prevScript, changedLock, 0, &error));

    CTransaction changedSequence = tx;
    changedSequence.m_vin[0].m_sequence = 0;
    BB_CHECK(!VerifyInput(prevScript, changedSequence, 0, &error));

    CTransaction changedVersion = tx;
    changedVersion.m_version = 2;
    BB_CHECK(!VerifyInput(prevScript, changedVersion, 0, &error));

    // An input index that does not exist never verifies.
    BB_CHECK(!VerifyInput(prevScript, tx, 1, &error));
}

BB_TEST(top_tx_signature_hash_construction) {
    CTransaction tx = TwoInputTx(KeyA(), KeyFilled(SECRET_B_FILL));
    CScript subscript = MakePayToKeyHash(KeyA().GetPubKey().GetId());

    // For the plain hash type the digest covers the transaction with every
    // input script emptied except the signed one, which carries the
    // sub-script, followed by the hash type as four bytes.
    for (unsigned int nIn = 0; nIn < tx.m_vin.size(); ++nIn) {
        CTransaction copy = tx;
        for (size_t i = 0; i < copy.m_vin.size(); ++i) {
            copy.m_vin[i].m_scriptSig = CScript();
        }
        copy.m_vin[nIn].m_scriptSig = subscript;
        CDataStream s;
        s << copy;
        s << (uint32)SIGHASH_ALL;
        BB_CHECK(SignatureHash(subscript, tx, nIn, SIGHASH_ALL) == Hash256(s));
    }

    // Scripts already present in the inputs do not influence the digest.
    CTransaction filled = tx;
    filled.m_vin[0].m_scriptSig = CScript().PushInt(1);
    filled.m_vin[1].m_scriptSig = CScript().PushInt(2);
    BB_CHECK(SignatureHash(subscript, filled, 0, SIGHASH_ALL)
             == SignatureHash(subscript, tx, 0, SIGHASH_ALL));

    // Each input, each hash type and each sub-script gives its own digest.
    uint256 all0 = SignatureHash(subscript, tx, 0, SIGHASH_ALL);
    uint256 all1 = SignatureHash(subscript, tx, 1, SIGHASH_ALL);
    uint256 none0 = SignatureHash(subscript, tx, 0, SIGHASH_NONE);
    uint256 single0 = SignatureHash(subscript, tx, 0, SIGHASH_SINGLE);
    uint256 anyone0 = SignatureHash(subscript, tx, 0, SIGHASH_ALL | SIGHASH_ANYONECANPAY);
    BB_CHECK(all0 != all1);
    BB_CHECK(all0 != none0);
    BB_CHECK(all0 != single0);
    BB_CHECK(none0 != single0);
    BB_CHECK(all0 != anyone0);
    CScript otherSub = MakePayToKeyHash(KeyFilled(SECRET_C_FILL).GetPubKey().GetId());
    BB_CHECK(SignatureHash(otherSub, tx, 0, SIGHASH_ALL) != all0);

    // Out of range input, and a single-output commitment without a
    // matching output, give the value one.
    uint256 one(1);
    BB_CHECK(SignatureHash(subscript, tx, 2, SIGHASH_ALL) == one);
    CTransaction oneOutput = tx;
    oneOutput.m_vout.pop_back();
    BB_CHECK(SignatureHash(subscript, oneOutput, 1, SIGHASH_SINGLE) == one);
    BB_CHECK(SignatureHash(subscript, oneOutput, 0, SIGHASH_SINGLE) != one);
}

BB_TEST(top_tx_build_sign_verify_tamper) {
    CKey keyA = KeyA();
    CKey keyB = KeyFilled(SECRET_B_FILL);
    CScript prevA = MakePayToKeyHash(keyA.GetPubKey().GetId());
    CScript prevB = MakePayToKeyHash(keyB.GetPubKey().GetId());

    CBasicKeyStore store;
    BB_CHECK(store.AddKey(keyA));
    BB_CHECK(store.AddKey(keyB));

    CTransaction tx = TwoInputTx(keyA, keyB);
    int error = SCRIPT_OK;
    BB_CHECK(!VerifyInput(prevA, tx, 0, &error));

    BB_CHECK(SignInput(store, prevA, tx, 0, SIGHASH_ALL));
    BB_CHECK(VerifyInput(prevA, tx, 0, &error));
    BB_CHECK(!VerifyInput(prevB, tx, 1, &error));
    BB_CHECK(SignInput(store, prevB, tx, 1, SIGHASH_ALL));
    BB_CHECK(VerifyInput(prevA, tx, 0, &error));
    BB_CHECK(VerifyInput(prevB, tx, 1, &error));

    // Each input script answers only its own output script.
    BB_CHECK(!VerifyInput(prevB, tx, 0, &error));
    BB_CHECK(!VerifyInput(prevA, tx, 1, &error));

    std::string reason;
    BB_CHECK(CheckTransaction(tx, &reason));
    BB_CHECK(IsStandardTransaction(tx, &reason));

    // The signed transaction survives the wire.
    CTransaction parsed;
    BB_CHECK(TxFromHex(TxToHex(tx).c_str(), parsed));
    BB_CHECK(parsed == tx);
    BB_CHECK(VerifyInput(prevA, parsed, 0, &error));
    BB_CHECK(VerifyInput(prevB, parsed, 1, &error));

    // Changing an output breaks both signatures.
    CTransaction changed = tx;
    changed.m_vout[1].m_value += 1;
    BB_CHECK(changed.GetHash() != tx.GetHash());
    BB_CHECK(!VerifyInput(prevA, changed, 0, &error));
    BB_CHECK(!VerifyInput(prevB, changed, 1, &error));

    // Swapping the two input scripts breaks both as well.
    CTransaction swapped = tx;
    swapped.m_vin[0].m_scriptSig = tx.m_vin[1].m_scriptSig;
    swapped.m_vin[1].m_scriptSig = tx.m_vin[0].m_scriptSig;
    BB_CHECK(!VerifyInput(prevA, swapped, 0, &error));
    BB_CHECK(!VerifyInput(prevB, swapped, 1, &error));

    // Flipping one bit anywhere in an input script: no variant may verify
    // as long as it still differs from the original.
    ByteVec sigBytes = tx.m_vin[0].m_scriptSig.Bytes();
    size_t accepted = 0;
    for (size_t i = 0; i < sigBytes.size(); ++i) {
        ByteVec flipped = sigBytes;
        flipped[i] ^= 0x04;
        CTransaction bad = tx;
        bad.m_vin[0].m_scriptSig = CScript(flipped);
        if (VerifyInput(prevA, bad, 0, &error)) {
            ++accepted;
        }
    }
    BB_CHECK(accepted == 0);

    // A store that lacks the key refuses; an out of range input refuses.
    CBasicKeyStore onlyB;
    BB_CHECK(onlyB.AddKey(keyB));
    CTransaction fresh = TwoInputTx(keyA, keyB);
    BB_CHECK(!SignInput(onlyB, prevA, fresh, 0, SIGHASH_ALL));
    BB_CHECK(!SignInput(store, prevA, fresh, 2, SIGHASH_ALL));
}

BB_TEST(top_tx_hash_types_limit_commitment) {
    CKey keyA = KeyA();
    CKey keyB = KeyFilled(SECRET_B_FILL);
    CScript prevA = MakePayToKeyHash(keyA.GetPubKey().GetId());
    CBasicKeyStore store;
    BB_CHECK(store.AddKey(keyA));
    int error = SCRIPT_OK;

    // No outputs committed: they may change afterwards.
    CTransaction none = TwoInputTx(keyA, keyB);
    BB_CHECK(SignInput(store, prevA, none, 0, SIGHASH_NONE));
    BB_CHECK(VerifyInput(prevA, none, 0, &error));
    none.m_vout[0].m_value -= CENT;
    none.m_vout.pop_back();
    BB_CHECK(VerifyInput(prevA, none, 0, &error));
    // The inputs are still committed.
    none.m_vin[1].m_prevout.m_n += 1;
    BB_CHECK(!VerifyInput(prevA, none, 0, &error));

    // Only the output with the index of the input is committed.
    CTransaction single = TwoInputTx(keyA, keyB);
    BB_CHECK(SignInput(store, prevA, single, 0, SIGHASH_SINGLE));
    BB_CHECK(VerifyInput(prevA, single, 0, &error));
    single.m_vout[1].m_value -= CENT;
    BB_CHECK(VerifyInput(prevA, single, 0, &error));
    single.m_vout[0].m_value -= CENT;
    BB_CHECK(!VerifyInput(prevA, single, 0, &error));

    // Only the signed input is committed: others may be added.
    CTransaction anyone = TwoInputTx(keyA, keyB);
    BB_CHECK(SignInput(store, prevA, anyone, 0, SIGHASH_ALL | SIGHASH_ANYONECANPAY));
    BB_CHECK(VerifyInput(prevA, anyone, 0, &error));
    anyone.m_vin.push_back(CTxIn(COutPoint(TagHash("late input"), 0), CScript(),
                                 SEQUENCE_FINAL));
    anyone.m_vin[1].m_prevout.m_n += 1;
    BB_CHECK(VerifyInput(prevA, anyone, 0, &error));
    anyone.m_vout[0].m_value -= CENT;
    BB_CHECK(!VerifyInput(prevA, anyone, 0, &error));

    // The hash type byte itself is covered by the signature.
    CTransaction retagged = TwoInputTx(keyA, keyB);
    BB_CHECK(SignInput(store, prevA, retagged, 0, SIGHASH_ALL));
    uint256 hash = SignatureHash(prevA, retagged, 0, SIGHASH_ALL);
    ByteVec der;
    BB_CHECK(keyA.Sign(hash, der));
    der.push_back((unsigned char)SIGHASH_NONE);
    retagged.m_vin[0].m_scriptSig = CScript().PushData(der).PushData(keyA.GetPubKey().Raw());
    BB_CHECK(!VerifyInput(prevA, retagged, 0, &error));
}

BB_TEST(top_tx_context_free_checks) {
    CKey keyA = KeyA();
    CKey keyB = KeyFilled(SECRET_B_FILL);
    std::string reason;

    CTransaction good = TwoInputTx(keyA, keyB);
    BB_CHECK(CheckTransaction(good, &reason));
    BB_CHECK(CheckTransaction(good, NULL));

    CTransaction noInputs = good;
    noInputs.m_vin.clear();
    reason.clear();
    BB_CHECK(!CheckTransaction(noInputs, &reason));
    BB_CHECK(!reason.empty());

    CTransaction noOutputs = good;
    noOutputs.m_vout.clear();
    BB_CHECK(!CheckTransaction(noOutputs, &reason));
    BB_CHECK(!CheckTransaction(noOutputs, NULL));

    CTransaction negative = good;
    negative.m_vout[0].m_value = -1;
    BB_CHECK(!CheckTransaction(negative, &reason));

    // The largest amount is allowed once; the sum of two outputs may not
    // exceed it.
    CTransaction maxOnce = good;
    maxOnce.m_vout[0].m_value = MAX_MONEY;
    maxOnce.m_vout[1].m_value = 0;
    BB_CHECK(CheckTransaction(maxOnce, &reason));
    CTransaction overOnce = good;
    overOnce.m_vout[0].m_value = MAX_MONEY + 1;
    BB_CHECK(!CheckTransaction(overOnce, &reason));
    CTransaction overSum = good;
    overSum.m_vout[0].m_value = MAX_MONEY;
    overSum.m_vout[1].m_value = 1;
    BB_CHECK(!CheckTransaction(overSum, &reason));

    CTransaction duplicate = good;
    duplicate.m_vin[1].m_prevout = duplicate.m_vin[0].m_prevout;
    BB_CHECK(!CheckTransaction(duplicate, &reason));

    // A null outpoint next to a real one is not a coinbase and not valid.
    CTransaction nullInput = good;
    nullInput.m_vin[1].m_prevout.SetNull();
    BB_CHECK(!nullInput.IsCoinBase());
    BB_CHECK(!CheckTransaction(nullInput, &reason));

    // Coinbase script length limits, at and around both bounds.
    BB_CHECK(!CheckTransaction(
        CoinbaseWithScript(CScript(ByteVec(COINBASE_SCRIPT_MIN_SIZE - 1, (unsigned char)OP_1))),
        &reason));
    BB_CHECK(CheckTransaction(
        CoinbaseWithScript(CScript(ByteVec(COINBASE_SCRIPT_MIN_SIZE, (unsigned char)OP_1))),
        &reason));
    BB_CHECK(CheckTransaction(
        CoinbaseWithScript(CScript(ByteVec(COINBASE_SCRIPT_MAX_SIZE, (unsigned char)OP_1))),
        &reason));
    BB_CHECK(!CheckTransaction(
        CoinbaseWithScript(CScript(ByteVec(COINBASE_SCRIPT_MAX_SIZE + 1, (unsigned char)OP_1))),
        &reason));
}

BB_TEST(top_tx_finality_and_fee_units) {
    CTransaction tx = TwoInputTx(KeyA(), KeyFilled(SECRET_B_FILL));
    const int lockHeight = 100;
    const int earlyHeight = 50;
    const int lateHeight = 200;
    const int64 lockTime = (int64)LOCKTIME_THRESHOLD + 100000;
    const int64 earlyTime = lockTime - 1000;
    const int64 lateTime = lockTime + 1000;

    // No lock time: always final.
    BB_CHECK(tx.IsFinal(earlyHeight, earlyTime));

    // A lock below the threshold is a block height.
    tx.m_lockTime = (uint32)lockHeight;
    tx.m_vin[0].m_sequence = 0;
    BB_CHECK(!tx.IsFinal(earlyHeight, lateTime));
    BB_CHECK(tx.IsFinal(lateHeight, earlyTime));

    // A lock at or above the threshold is a time and ignores the height.
    tx.m_lockTime = (uint32)lockTime;
    BB_CHECK(!tx.IsFinal(lateHeight, earlyTime));
    BB_CHECK(tx.IsFinal(earlyHeight, lateTime));

    // Final sequence numbers on every input switch the lock off.
    tx.m_vin[0].m_sequence = SEQUENCE_FINAL;
    BB_CHECK(tx.IsFinal(earlyHeight, earlyTime));

    // Fees are charged per started unit of FEE_UNIT_BYTES.
    BB_CHECK(GetFeeForSize(1, MIN_FEE_PER_KB) == MIN_FEE_PER_KB);
    BB_CHECK(GetFeeForSize(FEE_UNIT_BYTES, MIN_FEE_PER_KB) == MIN_FEE_PER_KB);
    BB_CHECK(GetFeeForSize(FEE_UNIT_BYTES + 1, MIN_FEE_PER_KB) == 2 * MIN_FEE_PER_KB);
    BB_CHECK(GetFeeForSize(REFERENCE_TX_SIZE, 0) == 0);
    BB_CHECK(IsDust(DUST_THRESHOLD - 1));
    BB_CHECK(!IsDust(DUST_THRESHOLD));
}
// refactor Base58Check round trip under load
// rename addr relay
// optimize descriptor parse
// simplify amount formatting
// simplify key pool refill on 32-bit builds
// drop coinbase split
