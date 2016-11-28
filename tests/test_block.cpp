#include "harness.h"

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "core_limits.h"
#include "core_amount.h"
#include "core_chain_params.h"
#include "core_data_stream.h"
#include "core_spv_node.h"
#include "encoding_hex.h"
#include "crypto_sha256d.h"
#include "script_opcodes.h"
#include "script_script.h"
#include "tx_outpoint.h"
#include "tx_inout.h"
#include "tx_transaction.h"
#include "block_header.h"
#include "block_block.h"
#include "block_merkle.h"
#include "block_check.h"
#include "pow_check.h"
#include "chain_state.h"

// The first block of both networks, built by hand and through the chain
// module, and Merkle inclusion proofs checked with the header-only client
// helpers.

namespace {

const char* const GENESIS_MERKLE_HEX =
    "c7965c558a42b30f974ca2a6a4af2c0119a89aeec1b1493b762dc7afc1f8f9de";
const char* const GENESIS_HASH_MAIN_HEX =
    "00000842a4d7de31e4ed138b91a0031a73ed7b689f98668324f346f8efd06431";
const char* const GENESIS_HASH_REGNET_HEX =
    "52f5d1bdd0ef60f5ecd9194438e9ff6505fed42a981e3f0db3779ef526981742";

// The 80 header bytes of both first blocks.
const char* const GENESIS_HEADER_MAIN_HEX =
    "01000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "def9f8c1afc72d763b49b1c1ee9aa819012cafa4a6a24c970fb3428a555c96c7"
    "0026236b"
    "ffff0f1e"
    "abae0300";
const char* const GENESIS_HEADER_REGNET_HEX =
    "01000000"
    "0000000000000000000000000000000000000000000000000000000000000000"
    "def9f8c1afc72d763b49b1c1ee9aa819012cafa4a6a24c970fb3428a555c96c7"
    "0026236b"
    "ffff7f20"
    "00000000";

const size_t GENESIS_MESSAGE_LENGTH = 57;

// Merkle roots over the double SHA-256 of the texts "leaf0", "leaf1" and
// so on, computed by the reference implementation.
struct CMerkleVector {
    unsigned int m_leaves;
    const char* m_rootHex;
};

const CMerkleVector MERKLE_VECTORS[] = {
    { 1, "595faa517753d9edc753074d8bd27b31348787b42443493cb95ce0804311f1b3" },
    { 2, "0be7bb08a118c39b521d059979ca51341d8ee6c5f8ba799a21ae41233c1b485e" },
    { 3, "45c8c3e89b6b092259daffb801ba7476082942f21cbcb5c9634d2277daf3cf4f" },
    { 4, "12c5ee13366bb6ef592e52b03b7fc42c0a9ecf660fef50f9ecd66db567968e66" },
    { 5, "00fc2de5465d8c8989263a89a7aa46b8a9dab0ae665ab9e838923a644f73247c" },
    { 7, "fa21b4329712875073b18614c156cab0bd64833a825c2f39868e0c23c36743b6" }
};

const unsigned int MAX_TREE_LEAVES = 17;

uint256 Leaf(unsigned int n) {
    char text[32];
    snprintf(text, sizeof(text), "leaf%u", n);
    return Hash256((const unsigned char*)text, strlen(text));
}

std::vector<uint256> Leaves(unsigned int count) {
    std::vector<uint256> leaves;
    for (unsigned int i = 0; i < count; ++i) {
        leaves.push_back(Leaf(i));
    }
    return leaves;
}

// The first block assembled field by field from the network parameters.
CBlock GenesisByHand(const CChainParams& params) {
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

    CBlock block;
    block.m_header.m_version = 1;
    block.m_header.m_hashPrev.SetNull();
    block.m_header.m_merkleRoot = tx.GetHash();
    block.m_header.m_time = params.m_genesisTime;
    block.m_header.m_bits = params.m_genesisBits;
    block.m_header.m_nonce = params.m_genesisNonce;
    block.m_vtx.push_back(tx);
    return block;
}

std::string BlockHex(const CBlock& block) {
    CDataStream s;
    s << block;
    return HexEncode(s.ToVector());
}

std::string HeaderHex(const CBlockHeader& header) {
    CDataStream s;
    s << header;
    return HexEncode(s.ToVector());
}

void CheckGenesis(int network, const char* hashHex, const char* headerHex) {
    const CChainParams& params = ParamsFor(network);
    BB_CHECK(strlen(params.m_genesisMessage) == GENESIS_MESSAGE_LENGTH);
    BB_CHECK_EQUAL_STR(std::string(params.m_genesisHashHex), hashHex);
    BB_CHECK_EQUAL_STR(std::string(params.m_genesisMerkleHex), GENESIS_MERKLE_HEX);

    CBlock byHand = GenesisByHand(params);
    BB_CHECK_EQUAL_STR(byHand.m_header.m_merkleRoot.GetHex(), GENESIS_MERKLE_HEX);
    BB_CHECK_EQUAL_STR(byHand.BuildMerkleRoot().GetHex(), GENESIS_MERKLE_HEX);
    BB_CHECK_EQUAL_STR(HeaderHex(byHand.m_header), headerHex);
    BB_CHECK_EQUAL_STR(byHand.GetHash().GetHex(), hashHex);
    BB_CHECK_EQUAL_STR(byHand.m_header.GetHash().GetHex(), hashHex);

    CBlock built = BuildGenesisBlock(params);
    BB_CHECK_EQUAL_STR(built.GetHash().GetHex(), hashHex);
    BB_CHECK_EQUAL_STR(built.m_header.m_merkleRoot.GetHex(), GENESIS_MERKLE_HEX);
    BB_CHECK(built.m_vtx.size() == 1);
    BB_CHECK_EQUAL_STR(BlockHex(built), BlockHex(byHand));

    // The stored hash satisfies the stored target, and the block passes
    // the context-free rules at its own timestamp.
    BB_CHECK(CheckProofOfWork(byHand.GetHash(), params.m_genesisBits, params));
    std::string reason;
    BB_CHECK(CheckBlockHeader(byHand.m_header, params, (int64)params.m_genesisTime, &reason));
    BB_CHECK(CheckBlock(byHand, params, (int64)params.m_genesisTime, &reason));
    BB_CHECK(CheckBlock(built, params, (int64)params.m_genesisTime, &reason));
}

} // namespace

BB_TEST(top_block_genesis_main) {
    CheckGenesis(NETWORK_MAIN, GENESIS_HASH_MAIN_HEX, GENESIS_HEADER_MAIN_HEX);
}

BB_TEST(top_block_genesis_regnet) {
    CheckGenesis(NETWORK_REGNET, GENESIS_HASH_REGNET_HEX, GENESIS_HEADER_REGNET_HEX);
}

BB_TEST(top_block_genesis_networks_differ_only_in_work) {
    CBlock mainBlock = GenesisByHand(ParamsFor(NETWORK_MAIN));
    CBlock regBlock = GenesisByHand(ParamsFor(NETWORK_REGNET));
    BB_CHECK(mainBlock.m_vtx[0] == regBlock.m_vtx[0]);
    BB_CHECK(mainBlock.m_header.m_merkleRoot == regBlock.m_header.m_merkleRoot);
    BB_CHECK(mainBlock.m_header.m_time == regBlock.m_header.m_time);
    BB_CHECK(mainBlock.m_header.m_bits != regBlock.m_header.m_bits);
    BB_CHECK(mainBlock.GetHash() != regBlock.GetHash());

    // The easy first block does not meet the target of the main network.
    BB_CHECK(!CheckProofOfWork(regBlock.GetHash(), ParamsFor(NETWORK_MAIN).m_genesisBits,
                               ParamsFor(NETWORK_MAIN)));
}

BB_TEST(top_block_genesis_tampering_is_detected) {
    const CChainParams& params = ParamsFor(NETWORK_REGNET);
    const int64 now = (int64)params.m_genesisTime;
    std::string reason;

    // A changed transaction no longer matches the Merkle root.
    CBlock changedTx = GenesisByHand(params);
    changedTx.m_vtx[0].m_vout[0].m_value += 1;
    BB_CHECK(changedTx.BuildMerkleRoot() != changedTx.m_header.m_merkleRoot);
    BB_CHECK(!CheckBlock(changedTx, params, now, &reason));
    BB_CHECK(!reason.empty());

    // A block needs a coinbase, and only one, in the first place.
    CBlock empty = GenesisByHand(params);
    empty.m_vtx.clear();
    BB_CHECK(!CheckBlock(empty, params, now, &reason));

    // The timestamp may be at most MAX_FUTURE_BLOCK_TIME ahead of the
    // clock that is passed in.
    CBlock good = GenesisByHand(params);
    BB_CHECK(CheckBlockHeader(good.m_header, params, now - MAX_FUTURE_BLOCK_TIME, &reason));
    BB_CHECK(!CheckBlockHeader(good.m_header, params, now - MAX_FUTURE_BLOCK_TIME - 1, &reason));
    BB_CHECK(!CheckBlock(good, params, now - MAX_FUTURE_BLOCK_TIME - 1, &reason));

    // On the main network every changed header field moves the hash away
    // from the mined one; with a target this hard the changed header does
    // not meet it.
    const CChainParams& mainParams = ParamsFor(NETWORK_MAIN);
    CBlock mined = GenesisByHand(mainParams);
    CBlockHeader other = mined.m_header;
    other.m_nonce += 1;
    BB_CHECK(other.GetHash() != mined.GetHash());
    BB_CHECK(!CheckBlockHeader(other, mainParams, now, &reason));
}

BB_TEST(top_block_merkle_reference_roots) {
    for (size_t i = 0; i < sizeof(MERKLE_VECTORS) / sizeof(MERKLE_VECTORS[0]); ++i) {
        std::vector<uint256> leaves = Leaves(MERKLE_VECTORS[i].m_leaves);
        BB_CHECK_EQUAL_STR(ComputeMerkleRoot(leaves).GetHex(), MERKLE_VECTORS[i].m_rootHex);

        CMerkleTree tree;
        tree.Build(leaves);
        BB_CHECK(!tree.Empty());
        BB_CHECK(tree.LeafCount() == MERKLE_VECTORS[i].m_leaves);
        BB_CHECK_EQUAL_STR(tree.Root().GetHex(), MERKLE_VECTORS[i].m_rootHex);
    }

    // One leaf is its own root, no leaves give the null hash.
    BB_CHECK(ComputeMerkleRoot(Leaves(1)) == Leaf(0));
    BB_CHECK(ComputeMerkleRoot(std::vector<uint256>()).IsNull());
    CMerkleTree none;
    BB_CHECK(none.Empty());
    BB_CHECK(none.LeafCount() == 0);
    BB_CHECK(none.Root().IsNull());
    std::vector<uint256> branch;
    BB_CHECK(!none.GetBranch(0, branch));

    // Two leaves: the root is the hash of the pair, in order.
    BB_CHECK(ComputeMerkleRoot(Leaves(2)) == Hash256Pair(Leaf(0), Leaf(1)));
    // Three leaves: the last one is paired with itself.
    BB_CHECK(ComputeMerkleRoot(Leaves(3))
             == Hash256Pair(Hash256Pair(Leaf(0), Leaf(1)), Hash256Pair(Leaf(2), Leaf(2))));
}

BB_TEST(top_block_merkle_branches_fold_to_root) {
    for (unsigned int count = 1; count <= MAX_TREE_LEAVES; ++count) {
        std::vector<uint256> leaves = Leaves(count);
        CMerkleTree tree;
        tree.Build(leaves);
        uint256 root = tree.Root();
        BB_CHECK(root == ComputeMerkleRoot(leaves));

        CSpvNode node;
        node.m_merkleRoot = root;

        // Depth of the tree: smallest d with 2^d >= count.
        size_t depth = 0;
        while (((size_t)1 << depth) < count) {
            ++depth;
        }

        for (unsigned int index = 0; index < count; ++index) {
            std::vector<uint256> branch;
            BB_CHECK(tree.GetBranch(index, branch));
            BB_CHECK(branch.size() == depth);
            BB_CHECK(FoldMerkleBranch(leaves[index], branch, index) == root);
            BB_CHECK(SpvVerifyInclusion(node, leaves[index], branch, index));

            // Another leaf value under the same branch does not verify.
            uint256 stranger = Leaf(count + index + 1000);
            BB_CHECK(!SpvVerifyInclusion(node, stranger, branch, index));

            // A damaged sibling hash does not verify.
            if (!branch.empty()) {
                std::vector<uint256> damaged = branch;
                damaged[damaged.size() - 1] = Leaf(index + 2000);
                BB_CHECK(!SpvVerifyInclusion(node, leaves[index], damaged, index));
            }
        }

        std::vector<uint256> outOfRange;
        BB_CHECK(!tree.GetBranch(count, outOfRange));
    }
}

BB_TEST(top_block_merkle_position_matters) {
    // In a full tree of four the two leaves of a pair cannot swap places.
    const unsigned int count = 4;
    std::vector<uint256> leaves = Leaves(count);
    CMerkleTree tree;
    tree.Build(leaves);
    CSpvNode node;
    node.m_merkleRoot = tree.Root();

    std::vector<uint256> branch;
    BB_CHECK(tree.GetBranch(0, branch));
    BB_CHECK(branch.size() == 2);
    if (branch.size() == 2) {
        BB_CHECK(branch[0] == leaves[1]);
        BB_CHECK(branch[1] == Hash256Pair(leaves[2], leaves[3]));
    }
    BB_CHECK(SpvVerifyInclusion(node, leaves[0], branch, 0));
    BB_CHECK(!SpvVerifyInclusion(node, leaves[0], branch, 1));
    BB_CHECK(!SpvVerifyInclusion(node, leaves[0], branch, 2));
    BB_CHECK(!SpvVerifyInclusion(node, leaves[0], branch, 3));

    // A leaf folded with an empty branch is its own root.
    std::vector<uint256> empty;
    BB_CHECK(FoldMerkleBranch(leaves[2], empty, 0) == leaves[2]);

    // A full tree has no repeated pair; an odd level repeats its last
    // node only as a pairing rule, which a list ending in two equal
    // hashes imitates.
    BB_CHECK(!tree.HasDuplicatePair());
    std::vector<uint256> repeated = Leaves(3);
    repeated.push_back(repeated[2]);
    CMerkleTree twin;
    twin.Build(repeated);
    BB_CHECK(twin.Root() == ComputeMerkleRoot(Leaves(3)));
    BB_CHECK(twin.HasDuplicatePair());
}

BB_TEST(top_block_transactions_proved_by_branch) {
    // A block with several transactions: each transaction hash is linked
    // to the header by its branch, as a header-only client would check.
    const unsigned int txCount = 6;
    CBlock block;
    block.m_header.m_version = BLOCK_CURRENT_VERSION;
    block.m_header.m_time = ParamsFor(NETWORK_REGNET).m_genesisTime + 1;
    block.m_header.m_bits = ParamsFor(NETWORK_REGNET).m_powLimitBits;
    for (unsigned int i = 0; i < txCount; ++i) {
        CTransaction tx;
        tx.m_version = TX_CURRENT_VERSION;
        tx.m_lockTime = 0;
        tx.m_vin.push_back(CTxIn(COutPoint(Leaf(i), i), CScript().PushInt(i + 1),
                                 SEQUENCE_FINAL));
        tx.m_vout.push_back(CTxOut((int64)(i + 1) * COIN, CScript().PushOp(OP_1)));
        block.m_vtx.push_back(tx);
    }
    block.m_header.m_merkleRoot = block.BuildMerkleRoot();

    std::vector<uint256> hashes;
    block.GetTxHashes(hashes);
    BB_CHECK(hashes.size() == txCount);
    BB_CHECK(ComputeMerkleRoot(hashes) == block.m_header.m_merkleRoot);

    CMerkleTree tree;
    tree.Build(hashes);
    BB_CHECK(tree.Root() == block.m_header.m_merkleRoot);

    CSpvNode node;
    node.m_hash = block.GetHash();
    node.m_hashPrev = block.m_header.m_hashPrev;
    node.m_merkleRoot = block.m_header.m_merkleRoot;
    node.m_height = 1;
    node.m_time = block.m_header.m_time;
    node.m_bits = block.m_header.m_bits;

    for (unsigned int i = 0; i < txCount && i < hashes.size(); ++i) {
        BB_CHECK(hashes[i] == block.m_vtx[i].GetHash());
        std::vector<uint256> branch;
        BB_CHECK(tree.GetBranch(i, branch));
        BB_CHECK(SpvVerifyInclusion(node, hashes[i], branch, i));
    }

    // A transaction that is not in the block has no valid proof.
    CTransaction outsider = block.m_vtx[0];
    outsider.m_lockTime = 7;
    std::vector<uint256> branch;
    BB_CHECK(tree.GetBranch(0, branch));
    BB_CHECK(!SpvVerifyInclusion(node, outsider.GetHash(), branch, 0));

    // A node that follows this one extends it; any other does not.
    CSpvNode child;
    child.m_hash = Leaf(1);
    child.m_hashPrev = node.m_hash;
    child.m_height = node.m_height + 1;
    BB_CHECK(child.Extends(node));
    BB_CHECK(!node.Extends(child));
    child.m_height = node.m_height + 2;
    BB_CHECK(!child.Extends(node));
}
// simplify descriptor parse
// consolidate CBlockLocator serialization
// guard fee estimation sample
// guard txmempool trim
