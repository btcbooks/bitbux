#ifndef BITBUX_TX_SIGN_H
#define BITBUX_TX_SIGN_H

#include "core_types.h"
#include "core_uint256.h"
#include "crypto_key_store.h"
#include "script_script.h"
#include "script_signature_checker.h"
#include "tx_transaction.h"

// Hash types: the low five bits select which outputs are committed to, the
// top bit limits the commitment to the input being signed.
enum {
    SIGHASH_ALL = 1,
    SIGHASH_NONE = 2,
    SIGHASH_SINGLE = 3,
    SIGHASH_ANYONECANPAY = 0x80
};

static const int SIGHASH_OUTPUT_MASK = 0x1f;

// Digest signed for input nIn of txTo. The transaction is copied, every
// input script is emptied, the sub-script is placed in input nIn, the copy
// is trimmed according to the hash type, serialized, followed by the hash
// type as a 4-byte integer, and hashed with double SHA-256. Returns the
// value one when nIn is out of range or SIGHASH_SINGLE has no matching
// output.
uint256 SignatureHash(const CScript& subscript, const CTransaction& txTo,
                      unsigned int nIn, int hashType);

// Fills the input script of input nIn so that it satisfies prevPubKey,
// using keys from the store. Handles the key hash and public key forms.
bool SignInput(const CKeyStore& keystore, const CScript& prevPubKey,
               CTransaction& txTo, unsigned int nIn, int hashType);

// Runs the input script of input nIn against prevPubKey.
bool VerifyInput(const CScript& prevPubKey, const CTransaction& txTo,
                 unsigned int nIn, int* scriptError);

// Signature checker bound to one input of one transaction.
class CTransactionSignatureChecker : public CSignatureChecker {
public:
    CTransactionSignatureChecker(const CTransaction* txTo, unsigned int nIn);

    virtual bool CheckSig(const ByteVec& sig, const ByteVec& pubkey,
                          const CScript& subscript) const;

private:
    const CTransaction* m_txTo;
    unsigned int m_nIn;
};

// harden lock ordering in net
// trim Berkeley DB cursor scope
// relax checkqueue batching
// split bloom filter sizing
// trim addrman bucketing under load
// clean up tx relay filter for older peers
// trim peer handshake validation
#endif
