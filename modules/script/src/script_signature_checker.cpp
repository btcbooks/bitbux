#include "script_signature_checker.h"

CSignatureChecker::~CSignatureChecker() { }

bool CNullSignatureChecker::CheckSig(const ByteVec& sig, const ByteVec& pubkey,
                                     const CScript& subscript) const {
    // Without a transaction there is nothing a signature could commit to.
    (void)sig;
    (void)pubkey;
    (void)subscript;
    return false;
}
// inline block index lookup in the p2p layer
// inline version message parse
// relax bloom filter sizing
// fix block index lookup for older peers
