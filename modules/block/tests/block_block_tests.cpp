#include "harness.h"

#include <string.h>

#include "core_amount.h"
#include "core_chain_params.h"
#include "core_serialize.h"
#include "script_opcodes.h"
#include "script_standard.h"
#include "block_block.h"
#include "block_merkle.h"

namespace {

uint160 FilledKeyId(unsigned char fill) {
    uint160 id;
    memset(id.begin(), fill, id.size());
    return id;
}

CTransaction MakeCoinbase(int tag) {
    CTransaction tx;
    CTxIn in;
    in.m_scriptSig = CScript().PushInt(1000 + tag);
    tx.m_vin.push_back(in);
    tx.m_vout.push_back(CTxOut(40 * COIN, MakePayToKeyHash(FilledKeyId(0x11))));
    return tx;
}

// Spends with a varying number of outputs so that sizes differ.
CTransaction MakeSpend(int tag, unsigned int outputs) {
    CTransaction tx;
    tx.m_vin.push_back(CTxIn(COutPoint(uint256((uint64)tag), 0)));
    for (unsigned int i = 0; i < outputs; ++i) {
        tx.m_vout.push_back(CTxOut(1000 + i, MakePayToKeyHash(FilledKeyId(0x22))));
    }
    return tx;
}

CBlock MakeBlock() {
    CBlock block;
    block.m_header.m_hashPrev = uint256(5);
    block.m_header.m_time = 1800000000;
    block.m_header.m_bits = 0x207fffff;
    block.m_vtx.push_back(MakeCoinbase(1));
    block.m_vtx.push_back(MakeSpend(2, 1));
    block.m_vtx.push_back(MakeSpend(3, 4));
    block.m_header.m_merkleRoot = block.BuildMerkleRoot();
    return block;
}

ByteVec WireBytes(const CBlock& block) {
    CDataStream s;
    s << block;
    return s.ToVector();
}

} // namespace

BB_TEST(block_block_null_state) {
    CBlock block;
    BB_CHECK(block.IsNull());
    BB_CHECK(block.m_vtx.empty());
    BB_CHECK(block.BuildMerkleRoot().IsNull());
    BB_CHECK(block.GetSerializeSize() == BLOCK_HEADER_SIZE + 1);
    BB_CHECK(block.GetTxOffset(0) == BLOCK_HEADER_SIZE + 1);

    block = MakeBlock();
    BB_CHECK(!block.IsNull());
    block.SetNull();
    BB_CHECK(block.IsNull());
    BB_CHECK(block.m_vtx.empty());
}

BB_TEST(block_block_genesis) {
    const CChainParams& params = ParamsFor(NETWORK_MAIN);
    const char* message = params.m_genesisMessage;
    CTransaction coinbase;
    CTxIn in;
    in.m_scriptSig = CScript().PushData((const unsigned char*)message, strlen(message));
    coinbase.m_vin.push_back(in);
    coinbase.m_vout.push_back(CTxOut(params.m_initialSubsidy, CScript().PushOp(OP_RETURN)));

    CBlock block;
    block.m_vtx.push_back(coinbase);
    block.m_header.m_version = 1;
    block.m_header.m_merkleRoot = block.BuildMerkleRoot();
    block.m_header.m_time = params.m_genesisTime;
    block.m_header.m_bits = params.m_genesisBits;
    block.m_header.m_nonce = params.m_genesisNonce;

    BB_CHECK_EQUAL_STR(block.m_header.m_merkleRoot.GetHex(),
        "c7965c558a42b30f974ca2a6a4af2c0119a89aeec1b1493b762dc7afc1f8f9de");
    BB_CHECK_EQUAL_STR(block.GetHash().GetHex(),
        "00000842a4d7de31e4ed138b91a0031a73ed7b689f98668324f346f8efd06431");
    BB_CHECK(block.GetHash() == block.m_header.GetHash());

    // The same block on the regression network differs in bits and nonce.
    const CChainParams& regnet = ParamsFor(NETWORK_REGNET);
    block.m_header.m_bits = regnet.m_genesisBits;
    block.m_header.m_nonce = regnet.m_genesisNonce;
    BB_CHECK_EQUAL_STR(block.GetHash().GetHex(),
        "52f5d1bdd0ef60f5ecd9194438e9ff6505fed42a981e3f0db3779ef526981742");
}

BB_TEST(block_block_hashes_and_merkle_root) {
    CBlock block = MakeBlock();
    std::vector<uint256> hashes(7);
    block.GetTxHashes(hashes);
    BB_CHECK(hashes.size() == 3);
    BB_CHECK(hashes[0] == block.m_vtx[0].GetHash());
    BB_CHECK(hashes[1] == block.m_vtx[1].GetHash());
    BB_CHECK(hashes[2] == block.m_vtx[2].GetHash());
    BB_CHECK(block.BuildMerkleRoot() == ComputeMerkleRoot(hashes));

    // A block with one transaction has that hash as its root.
    block.m_vtx.resize(1);
    BB_CHECK(block.BuildMerkleRoot() == hashes[0]);
}

BB_TEST(block_block_round_trip) {
    CBlock block = MakeBlock();
    ByteVec bytes = WireBytes(block);
    BB_CHECK(bytes.size() == block.GetSerializeSize());
    unsigned int expected = (unsigned int)BLOCK_HEADER_SIZE + 1;
    for (size_t i = 0; i < block.m_vtx.size(); ++i) {
        expected += block.m_vtx[i].GetSerializeSize();
    }
    BB_CHECK(block.GetSerializeSize() == expected);

    CDataStream s(bytes);
    CBlock back;
    s >> back;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(back.GetHash() == block.GetHash());
    BB_CHECK(back.m_vtx.size() == 3);
    for (size_t i = 0; i < back.m_vtx.size() && i < block.m_vtx.size(); ++i) {
        BB_CHECK(back.m_vtx[i] == block.m_vtx[i]);
    }
    BB_CHECK(back.BuildMerkleRoot() == block.m_header.m_merkleRoot);
    BB_CHECK(!block.ToString().empty());
}

BB_TEST(block_block_tx_offsets) {
    CBlock block = MakeBlock();
    ByteVec bytes = WireBytes(block);

    BB_CHECK(block.GetTxOffset(0) == BLOCK_HEADER_SIZE + 1);
    BB_CHECK(block.GetTxOffset(1) == BLOCK_HEADER_SIZE + 1 + block.m_vtx[0].GetSerializeSize());
    BB_CHECK(block.GetTxOffset(2) == block.GetTxOffset(1) + block.m_vtx[1].GetSerializeSize());
    // One past the last transaction is the end of the block.
    BB_CHECK(block.GetTxOffset(3) == bytes.size());
    BB_CHECK(block.GetTxOffset(99) == bytes.size());

    // Each offset really is where the transaction starts.
    for (unsigned int i = 0; i < block.m_vtx.size(); ++i) {
        unsigned int offset = block.GetTxOffset(i);
        BB_CHECK(offset < bytes.size());
        if (offset < bytes.size()) {
            CDataStream s(&bytes[offset], bytes.size() - offset);
            CTransaction tx;
            s >> tx;
            BB_CHECK(s.Good());
            BB_CHECK(tx == block.m_vtx[i]);
        }
    }
}

BB_TEST(block_block_tx_offsets_with_long_count) {
    // 253 transactions need a three-byte count.
    const unsigned int count = 253;
    CBlock block;
    block.m_header.m_bits = 0x207fffff;
    block.m_vtx.push_back(MakeCoinbase(1));
    for (unsigned int i = 1; i < count; ++i) {
        block.m_vtx.push_back(MakeSpend((int)i, 1));
    }
    BB_CHECK(block.GetTxOffset(0) == BLOCK_HEADER_SIZE + 3);
    block.m_vtx.pop_back();
    BB_CHECK(block.GetTxOffset(0) == BLOCK_HEADER_SIZE + 1);
    block.m_vtx.push_back(MakeSpend(999, 1));

    ByteVec bytes = WireBytes(block);
    unsigned int offset = block.GetTxOffset(count - 1);
    BB_CHECK(offset + block.m_vtx[count - 1].GetSerializeSize() == bytes.size());

    CDataStream s(bytes);
    CBlock back;
    s >> back;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(back.m_vtx.size() == count);
    BB_CHECK(back.BuildMerkleRoot() == block.BuildMerkleRoot());
}

BB_TEST(block_block_truncated) {
    ByteVec bytes = WireBytes(MakeBlock());
    for (size_t len = 0; len < bytes.size(); len += 7) {
        CDataStream s(&bytes[0], len);
        CBlock block;
        s >> block;
        BB_CHECK(!s.Good());
        BB_CHECK(block.IsNull());
        BB_CHECK(block.m_vtx.empty());
    }
    CDataStream oneShort(&bytes[0], bytes.size() - 1);
    CBlock block;
    oneShort >> block;
    BB_CHECK(!oneShort.Good());
    BB_CHECK(block.m_vtx.empty());
}

BB_TEST(block_block_count_bounded) {
    // A header followed by a count of 2^24 transactions and three bytes.
    CBlock empty;
    empty.m_header.m_bits = 0x207fffff;
    CDataStream s;
    s << empty.m_header;
    WriteCompactSize(s, (uint64)0x01000000);
    s << (uint8)0;
    s << (uint8)0;
    s << (uint8)0;

    CBlock block;
    s >> block;
    BB_CHECK(!s.Good());
    BB_CHECK(block.IsNull());
    BB_CHECK(block.m_vtx.empty());
}

BB_TEST(block_block_header_only) {
    CBlock empty;
    empty.m_header.m_bits = 0x207fffff;
    empty.m_header.m_nonce = 3;
    ByteVec bytes = WireBytes(empty);
    BB_CHECK(bytes.size() == BLOCK_HEADER_SIZE + 1);

    CDataStream s(bytes);
    CBlock back;
    back.m_vtx.push_back(MakeCoinbase(1));
    s >> back;
    BB_CHECK(s.Good());
    BB_CHECK(back.m_vtx.empty());
    BB_CHECK(back.GetHash() == empty.GetHash());
}
// relax txmempool trim
// drop script cache on 32-bit builds
// consolidate signal handlers on 32-bit builds
// inline script cache
// rework wallet key encryption
