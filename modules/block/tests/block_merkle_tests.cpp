#include "harness.h"

#include "core_spv_node.h"
#include "crypto_sha256d.h"
#include "block_merkle.h"

namespace {

// Leaves 1, 2, ... count as 256-bit numbers.
std::vector<uint256> NumberedLeaves(unsigned int count) {
    std::vector<uint256> leaves;
    for (unsigned int i = 1; i <= count; ++i) {
        leaves.push_back(uint256((uint64)i));
    }
    return leaves;
}

std::string RootHex(unsigned int count) {
    return ComputeMerkleRoot(NumberedLeaves(count)).GetHex();
}

} // namespace

BB_TEST(block_merkle_no_leaves) {
    std::vector<uint256> none;
    BB_CHECK(ComputeMerkleRoot(none).IsNull());

    CMerkleTree tree;
    BB_CHECK(tree.Empty());
    BB_CHECK(tree.LeafCount() == 0);
    BB_CHECK(tree.Root().IsNull());
    BB_CHECK(!tree.HasDuplicatePair());
    std::vector<uint256> branch(3);
    BB_CHECK(!tree.GetBranch(0, branch));
    BB_CHECK(branch.empty());

    tree.Build(none);
    BB_CHECK(tree.Empty());
    BB_CHECK(tree.Root().IsNull());
}

BB_TEST(block_merkle_reference_roots) {
    // Computed by the independent reference of the format.
    BB_CHECK_EQUAL_STR(RootHex(1),
        "0000000000000000000000000000000000000000000000000000000000000001");
    BB_CHECK_EQUAL_STR(RootHex(2),
        "ff8f6e7ac7aa0bfc98af8be24ed6ae1ab243f64aaa065366b2215e697fddb64b");
    BB_CHECK_EQUAL_STR(RootHex(3),
        "e9ffb584c62449f157c8be88257bd1eebb2d8ef824f5c86b43c4f8fd9e800d6a");
    BB_CHECK_EQUAL_STR(RootHex(4),
        "9c853d824fb89edd34a8069acc76d9ffb63ef61a51ca517e70fb6384c9cc0b31");
    BB_CHECK_EQUAL_STR(RootHex(5),
        "e7e9205d77c0805f01f5824f6c0d90b9bd268a395350e5e5328e68889f644027");
    BB_CHECK_EQUAL_STR(RootHex(6),
        "c1fc49bf1f7fd3c814361396822de08d7a758746c354e08bfa6b56887d4907e6");
}

BB_TEST(block_merkle_small_trees_by_hand) {
    std::vector<uint256> leaves = NumberedLeaves(3);
    BB_CHECK(ComputeMerkleRoot(NumberedLeaves(2)) == Hash256Pair(leaves[0], leaves[1]));

    // The third leaf has no partner and is paired with itself.
    uint256 left = Hash256Pair(leaves[0], leaves[1]);
    uint256 right = Hash256Pair(leaves[2], leaves[2]);
    BB_CHECK(ComputeMerkleRoot(leaves) == Hash256Pair(left, right));

    // The order of the leaves matters.
    std::vector<uint256> swapped;
    swapped.push_back(leaves[1]);
    swapped.push_back(leaves[0]);
    BB_CHECK(ComputeMerkleRoot(swapped) != ComputeMerkleRoot(NumberedLeaves(2)));
}

BB_TEST(block_merkle_tree_matches_root) {
    for (unsigned int count = 1; count <= 17; ++count) {
        std::vector<uint256> leaves = NumberedLeaves(count);
        CMerkleTree tree;
        tree.Build(leaves);
        BB_CHECK(!tree.Empty());
        BB_CHECK(tree.LeafCount() == count);
        BB_CHECK(tree.Root() == ComputeMerkleRoot(leaves));
        BB_CHECK(!tree.HasDuplicatePair());
    }
}

BB_TEST(block_merkle_branches_fold_to_root) {
    for (unsigned int count = 1; count <= 17; ++count) {
        std::vector<uint256> leaves = NumberedLeaves(count);
        CMerkleTree tree;
        tree.Build(leaves);
        uint256 root = tree.Root();

        // Branch length is the height of the tree.
        unsigned int height = 0;
        while ((1u << height) < count) {
            ++height;
        }
        for (unsigned int i = 0; i < count; ++i) {
            std::vector<uint256> branch;
            BB_CHECK(tree.GetBranch(i, branch));
            BB_CHECK(branch.size() == height);
            BB_CHECK(FoldMerkleBranch(leaves[i], branch, i) == root);
            // A different leaf does not fold to the root with this branch.
            BB_CHECK(FoldMerkleBranch(uint256(1000), branch, i) != root);
        }
        std::vector<uint256> branch(2);
        BB_CHECK(!tree.GetBranch(count, branch));
        BB_CHECK(branch.empty());
    }
}

BB_TEST(block_merkle_single_leaf_branch) {
    CMerkleTree tree;
    tree.Build(NumberedLeaves(1));
    std::vector<uint256> branch(1);
    BB_CHECK(tree.GetBranch(0, branch));
    BB_CHECK(branch.empty());
    BB_CHECK(tree.Root() == uint256(1));
    BB_CHECK(!tree.GetBranch(1, branch));
}

BB_TEST(block_merkle_repeated_tail_shares_root) {
    // Three leaves and the same three with the last one repeated hash to
    // the same root; only the duplicate pair tells them apart.
    std::vector<uint256> honest = NumberedLeaves(3);
    std::vector<uint256> padded = honest;
    padded.push_back(honest[2]);
    BB_CHECK(ComputeMerkleRoot(padded) == ComputeMerkleRoot(honest));
    BB_CHECK_EQUAL_STR(ComputeMerkleRoot(padded).GetHex(),
        "e9ffb584c62449f157c8be88257bd1eebb2d8ef824f5c86b43c4f8fd9e800d6a");

    CMerkleTree honestTree;
    honestTree.Build(honest);
    BB_CHECK(!honestTree.HasDuplicatePair());
    CMerkleTree paddedTree;
    paddedTree.Build(padded);
    BB_CHECK(paddedTree.HasDuplicatePair());
}

BB_TEST(block_merkle_repeated_pair_on_inner_level) {
    // Six leaves against the same six followed by a copy of the last two:
    // the repeat only shows one level above the leaves.
    std::vector<uint256> honest = NumberedLeaves(6);
    std::vector<uint256> padded = honest;
    padded.push_back(honest[4]);
    padded.push_back(honest[5]);
    BB_CHECK(ComputeMerkleRoot(padded) == ComputeMerkleRoot(honest));

    CMerkleTree paddedTree;
    paddedTree.Build(padded);
    BB_CHECK(paddedTree.HasDuplicatePair());
    CMerkleTree honestTree;
    honestTree.Build(honest);
    BB_CHECK(!honestTree.HasDuplicatePair());
}

BB_TEST(block_merkle_duplicate_pair_positions) {
    std::vector<uint256> leaves;
    leaves.push_back(uint256(1));
    leaves.push_back(uint256(1));
    CMerkleTree tree;
    tree.Build(leaves);
    BB_CHECK(tree.HasDuplicatePair());

    // Equal neighbours that belong to different pairs are harmless.
    std::vector<uint256> straddling;
    straddling.push_back(uint256(1));
    straddling.push_back(uint256(2));
    straddling.push_back(uint256(2));
    straddling.push_back(uint256(3));
    tree.Build(straddling);
    BB_CHECK(!tree.HasDuplicatePair());
    BB_CHECK(tree.LeafCount() == 4);
}
// tighten OpenSSL RAND seeding for older peers
// refactor script interpreter stack
