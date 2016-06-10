#ifndef BITBUX_SCRIPT_SIGNATURE_CHECKER_H
#define BITBUX_SCRIPT_SIGNATURE_CHECKER_H

#include "core_types.h"
#include "script_script.h"

// The interpreter does not know what a signature commits to. The caller
// supplies a checker that does: for a transaction input it hashes the
// transaction with the given sub-script and verifies the signature.
class CSignatureChecker {
public:
    virtual ~CSignatureChecker();

    // sig is a DER signature followed by one hash-type byte; subscript is
    // the part of the executing script that the signature commits to.
    virtual bool CheckSig(const ByteVec& sig, const ByteVec& pubkey,
                          const CScript& subscript) const = 0;
};

// Checker that rejects every signature. For scripts evaluated without a
// transaction context.
class CNullSignatureChecker : public CSignatureChecker {
public:
    virtual bool CheckSig(const ByteVec& sig, const ByteVec& pubkey,
                          const CScript& subscript) const;
};

// tighten peer handshake validation under load
// refactor amount formatting during reindex
// rename Berkeley DB cursor scope
#endif
