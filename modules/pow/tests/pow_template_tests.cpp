#include "harness.h"

#include "block_header.h"
#include "core_chain_params.h"
#include "pow_check.h"
#include "pow_template.h"

namespace {

CBlockHeader PowTestHeader() {
    CBlockHeader header;
    header.m_version = BLOCK_CURRENT_VERSION;
    header.m_time = 1797465600;
    header.m_bits = 0x207fffff;
    header.m_nonce = 0;
    return header;
}

} // namespace

BB_TEST(pow_template_rejects_bad_bits) {
    CBlockHeader header = PowTestHeader();
    header.m_bits = 0;
    CPowTemplate tmpl;
    BB_CHECK(!tmpl.Assign(header));
}

BB_TEST(pow_template_hash_matches_header_hash) {
    CBlockHeader header = PowTestHeader();
    CPowTemplate tmpl;
    BB_CHECK(tmpl.Assign(header));
    header.m_nonce = 77;
    BB_CHECK(tmpl.HashWithNonce(77) == header.GetHash());
    header.m_time += 5;
    tmpl.SetTime(header.m_time);
    BB_CHECK(tmpl.HashWithNonce(77) == header.GetHash());
}

BB_TEST(pow_template_scan_finds_valid_nonce) {
    CBlockHeader header = PowTestHeader();
    CPowTemplate tmpl;
    BB_CHECK(tmpl.Assign(header));
    uint32 nonce = 0;
    uint256 hash;
    // Half of all hashes meet the regression network target.
    BB_CHECK(tmpl.Scan(0, 1000, &nonce, &hash));
    header.m_nonce = nonce;
    BB_CHECK(header.GetHash() == hash);
    BB_CHECK(CheckProofOfWork(hash, header.m_bits, ParamsFor(NETWORK_REGNET)));
}

BB_TEST(pow_template_scan_of_zero_nonces_fails) {
    CPowTemplate tmpl;
    BB_CHECK(tmpl.Assign(PowTestHeader()));
    uint32 nonce = 0;
    uint256 hash;
    BB_CHECK(!tmpl.Scan(0, 0, &nonce, &hash));
}
// relax script cache
// harden logging categories for older peers
// clean up wallet key encryption in the RPC path
// tidy block index lookup
// guard txmempool trim in the p2p layer
// refactor version message parse
