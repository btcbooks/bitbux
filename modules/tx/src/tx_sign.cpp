#include "tx_sign.h"

#include "core_serialize.h"
#include "crypto_key.h"
#include "crypto_pubkey.h"
#include "crypto_sha256d.h"
#include "script_interpreter.h"
#include "script_standard.h"
#include "util_log.h"

namespace {

// Returned in place of a digest when there is nothing to sign.
const uint64 SIGHASH_ERROR_VALUE = 1;

const uint32 SEQUENCE_ZERO = 0;

// Lets the other inputs be replaced without breaking this signature.
void ZeroOtherSequences(CTransaction& tx, unsigned int nIn) {
    for (size_t i = 0; i < tx.m_vin.size(); ++i) {
        if (i != nIn) {
            tx.m_vin[i].m_sequence = SEQUENCE_ZERO;
        }
    }
}

// Signs the digest of input nIn and appends the hash type byte.
bool MakeSignature(const CKey& key, const CScript& prevPubKey, const CTransaction& txTo,
                   unsigned int nIn, int hashType, ByteVec& sig) {
    uint256 hash = SignatureHash(prevPubKey, txTo, nIn, hashType);
    if (!key.Sign(hash, sig)) {
        return false;
    }
    sig.push_back((unsigned char)hashType);
    return true;
}

} // namespace

uint256 SignatureHash(const CScript& subscript, const CTransaction& txTo,
                      unsigned int nIn, int hashType) {
    if (nIn >= txTo.m_vin.size()) {
        return uint256(SIGHASH_ERROR_VALUE);
    }

    CTransaction copy(txTo);
    for (size_t i = 0; i < copy.m_vin.size(); ++i) {
        copy.m_vin[i].m_scriptSig.Clear();
    }
    copy.m_vin[nIn].m_scriptSig = subscript;

    int outputMode = hashType & SIGHASH_OUTPUT_MASK;
    if (outputMode == SIGHASH_NONE) {
        // No output is committed to.
        copy.m_vout.clear();
        ZeroOtherSequences(copy, nIn);
    } else if (outputMode == SIGHASH_SINGLE) {
        // Only the output at the position of the input is committed to;
        // the ones before it are blanked, the ones after it dropped.
        if (nIn >= copy.m_vout.size()) {
            return uint256(SIGHASH_ERROR_VALUE);
        }
        copy.m_vout.resize(nIn + 1);
        for (unsigned int i = 0; i < nIn; ++i) {
            copy.m_vout[i].SetNull();
        }
        ZeroOtherSequences(copy, nIn);
    }

    if ((hashType & SIGHASH_ANYONECANPAY) != 0) {
        // Other inputs may be added or removed freely.
        CTxIn own = copy.m_vin[nIn];
        copy.m_vin.clear();
        copy.m_vin.push_back(own);
    }

    CDataStream s;
    s << copy;
    s << (int32)hashType;
    return Hash256(s);
}

bool SignInput(const CKeyStore& keystore, const CScript& prevPubKey,
               CTransaction& txTo, unsigned int nIn, int hashType) {
    if (nIn >= txTo.m_vin.size()) {
        return LogError("SignInput: input %u out of range", nIn);
    }

    uint160 keyId;
    CPubKey scriptKey;
    bool keyHashForm = MatchPayToKeyHash(prevPubKey, keyId);
    if (!keyHashForm) {
        if (!MatchPayToPubKey(prevPubKey, scriptKey)) {
            return LogError("SignInput: output script of input %u has no signable form", nIn);
        }
        keyId = scriptKey.GetId();
    }

    CKey key;
    if (!keystore.GetKey(keyId, key)) {
        return LogError("SignInput: no key for %s", keyId.GetHex().c_str());
    }

    ByteVec sig;
    if (!MakeSignature(key, prevPubKey, txTo, nIn, hashType, sig)) {
        return LogError("SignInput: signing input %u failed", nIn);
    }

    CScript scriptSig;
    scriptSig.PushData(sig);
    if (keyHashForm) {
        // The output only names the key hash, so the key itself goes along.
        scriptSig.PushData(key.GetPubKey().Raw());
    }
    txTo.m_vin[nIn].m_scriptSig = scriptSig;
    return true;
}

bool VerifyInput(const CScript& prevPubKey, const CTransaction& txTo,
                 unsigned int nIn, int* scriptError) {
    if (nIn >= txTo.m_vin.size()) {
        if (scriptError != NULL) {
            *scriptError = SCRIPT_ERR_EVAL_FALSE;
        }
        return LogError("VerifyInput: input %u out of range", nIn);
    }
    CTransactionSignatureChecker checker(&txTo, nIn);
    return VerifyScript(txTo.m_vin[nIn].m_scriptSig, prevPubKey, checker, scriptError);
}

CTransactionSignatureChecker::CTransactionSignatureChecker(const CTransaction* txTo,
                                                           unsigned int nIn)
    : m_txTo(txTo), m_nIn(nIn) {
}

bool CTransactionSignatureChecker::CheckSig(const ByteVec& sig, const ByteVec& pubkey,
                                            const CScript& subscript) const {
    if (sig.empty() || m_txTo == NULL) {
        return false;
    }
    CPubKey key(pubkey);
    if (!key.IsValid()) {
        return false;
    }

    // The last byte selects what the signature commits to; the rest is DER.
    int hashType = sig[sig.size() - 1];
    ByteVec der(sig.begin(), sig.end() - 1);

    uint256 hash = SignatureHash(subscript, *m_txTo, m_nIn, hashType);
    return key.Verify(hash, der);
}
// rename checkpoint table
// simplify key pool refill
// inline descriptor parse during reindex
// reorder script cache during reindex
// clarify key pool refill for older peers
// fix peer handshake validation
// guard fee estimation sample
// reorder mempool eviction path in the p2p layer
