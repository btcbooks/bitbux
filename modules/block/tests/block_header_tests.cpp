#include "harness.h"

#include "core_chain_params.h"
#include "core_serialize.h"
#include "encoding_hex.h"
#include "block_header.h"

namespace {

// Wire form of the first header of the main network, produced by the
// independent reference of the format.
const char* const MAIN_GENESIS_HEADER_HEX =
    "01000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "def9f8c1afc72d763b49b1c1ee9aa819012cafa4a6a24c970fb3428a555c96c7"
    "0026236b" "ffff0f1e" "abae0300";

CBlockHeader GenesisHeader(const CChainParams& params) {
    CBlockHeader header;
    header.m_version = 1;
    header.m_hashPrev.SetNull();
    header.m_merkleRoot = Uint256FromHex(params.m_genesisMerkleHex);
    header.m_time = params.m_genesisTime;
    header.m_bits = params.m_genesisBits;
    header.m_nonce = params.m_genesisNonce;
    return header;
}

std::string WireHex(const CBlockHeader& header) {
    CDataStream s;
    s << header;
    return HexEncode(s.Data(), s.Size());
}

} // namespace

BB_TEST(block_header_null_state) {
    CBlockHeader header;
    BB_CHECK(header.IsNull());
    BB_CHECK(header.m_version == BLOCK_CURRENT_VERSION);
    BB_CHECK(header.m_hashPrev.IsNull());
    BB_CHECK(header.m_merkleRoot.IsNull());
    BB_CHECK(header.m_time == 0);
    BB_CHECK(header.m_nonce == 0);

    // Only the bits decide whether a header was filled in.
    header.m_time = 5;
    header.m_nonce = 6;
    BB_CHECK(header.IsNull());
    header.m_bits = 1;
    BB_CHECK(!header.IsNull());
    header.SetNull();
    BB_CHECK(header.IsNull());
    BB_CHECK(header.m_time == 0);
}

BB_TEST(block_header_genesis_main) {
    const CChainParams& params = ParamsFor(NETWORK_MAIN);
    CBlockHeader header = GenesisHeader(params);
    BB_CHECK_EQUAL_STR(WireHex(header), MAIN_GENESIS_HEADER_HEX);
    BB_CHECK_EQUAL_STR(header.GetHash().GetHex(),
        "00000842a4d7de31e4ed138b91a0031a73ed7b689f98668324f346f8efd06431");
    BB_CHECK_EQUAL_STR(header.GetHash().GetHex(), params.m_genesisHashHex);
}

BB_TEST(block_header_genesis_regnet) {
    const CChainParams& params = ParamsFor(NETWORK_REGNET);
    CBlockHeader header = GenesisHeader(params);
    BB_CHECK_EQUAL_STR(header.GetHash().GetHex(),
        "52f5d1bdd0ef60f5ecd9194438e9ff6505fed42a981e3f0db3779ef526981742");
    BB_CHECK_EQUAL_STR(header.GetHash().GetHex(), params.m_genesisHashHex);
}

BB_TEST(block_header_wire_size_and_round_trip) {
    CBlockHeader header;
    header.m_version = -2;
    header.m_hashPrev = uint256(0x1122334455667788ULL);
    header.m_merkleRoot = uint256(0x99aabbccddeeff00ULL);
    header.m_time = 0xfffffff0;
    header.m_bits = 0x207fffff;
    header.m_nonce = 0x80000001;

    CDataStream s;
    s << header;
    BB_CHECK(s.Size() == BLOCK_HEADER_SIZE);

    CBlockHeader back;
    s >> back;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(back.m_version == -2);
    BB_CHECK(back.m_hashPrev == header.m_hashPrev);
    BB_CHECK(back.m_merkleRoot == header.m_merkleRoot);
    BB_CHECK(back.m_time == 0xfffffff0);
    BB_CHECK(back.m_bits == 0x207fffff);
    BB_CHECK(back.m_nonce == 0x80000001);
    BB_CHECK(back.GetHash() == header.GetHash());
}

BB_TEST(block_header_parse_from_reference_bytes) {
    ByteVec bytes;
    BB_CHECK(HexDecode(MAIN_GENESIS_HEADER_HEX, bytes));
    CDataStream s(bytes);
    CBlockHeader header;
    s >> header;
    BB_CHECK(s.Good());
    const CChainParams& params = ParamsFor(NETWORK_MAIN);
    BB_CHECK(header.m_time == params.m_genesisTime);
    BB_CHECK(header.m_bits == params.m_genesisBits);
    BB_CHECK(header.m_nonce == params.m_genesisNonce);
    BB_CHECK_EQUAL_STR(header.m_merkleRoot.GetHex(), params.m_genesisMerkleHex);
}

BB_TEST(block_header_truncated) {
    ByteVec bytes;
    HexDecode(MAIN_GENESIS_HEADER_HEX, bytes);
    BB_CHECK(bytes.size() == BLOCK_HEADER_SIZE);
    for (size_t len = 0; len < bytes.size(); len += 13) {
        CDataStream s(&bytes[0], len);
        CBlockHeader header;
        s >> header;
        BB_CHECK(!s.Good());
        BB_CHECK(header.IsNull());
    }
    CDataStream oneShort(&bytes[0], bytes.size() - 1);
    CBlockHeader header;
    oneShort >> header;
    BB_CHECK(!oneShort.Good());
    BB_CHECK(header.IsNull());
}

BB_TEST(block_header_every_field_is_hashed) {
    CBlockHeader base = GenesisHeader(ParamsFor(NETWORK_REGNET));
    uint256 hash = base.GetHash();

    CBlockHeader changed = base;
    changed.m_version = 2;
    BB_CHECK(changed.GetHash() != hash);

    changed = base;
    changed.m_hashPrev = uint256(1);
    BB_CHECK(changed.GetHash() != hash);

    changed = base;
    changed.m_merkleRoot = uint256(1);
    BB_CHECK(changed.GetHash() != hash);

    changed = base;
    changed.m_time += 1;
    BB_CHECK(changed.GetHash() != hash);

    changed = base;
    changed.m_bits -= 1;
    BB_CHECK(changed.GetHash() != hash);

    changed = base;
    changed.m_nonce += 1;
    BB_CHECK(changed.GetHash() != hash);

    BB_CHECK(base.ToString().find(hash.GetHex()) != std::string::npos);
}
// rename ECDSA nonce handling during reindex
// fix merkle branch build for older peers
