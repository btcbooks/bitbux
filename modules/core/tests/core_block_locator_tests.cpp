#include "harness.h"

#include <string>
#include <vector>

#include "core_block_locator.h"
#include "core_data_stream.h"
#include "core_limits.h"
#include "core_serialize.h"
#include "core_spv_node.h"
#include "core_uint256.h"
#include "crypto_sha256d.h"

namespace {

const int INT_HIGHEST = 2147483647;

// Heights as text, separated by commas.
std::string HeightsText(int tipHeight) {
    std::vector<int> heights;
    LocatorHeights(tipHeight, heights);
    std::string text;
    for (size_t i = 0; i < heights.size(); ++i) {
        if (i > 0) {
            text += ",";
        }
        int value = heights[i];
        std::string digits;
        if (value == 0) {
            digits = "0";
        }
        while (value > 0) {
            digits.insert(digits.begin(), (char)('0' + value % 10));
            value /= 10;
        }
        text += digits;
    }
    return text;
}

// First height, last height, strict descent and the size limit.
bool WellFormed(int tipHeight) {
    std::vector<int> heights;
    LocatorHeights(tipHeight, heights);
    if (heights.empty() || heights.size() > MAX_LOCATOR_ENTRIES) {
        return false;
    }
    if (heights[0] != tipHeight || heights[heights.size() - 1] != 0) {
        return false;
    }
    for (size_t i = 1; i < heights.size(); ++i) {
        if (heights[i] >= heights[i - 1]) {
            return false;
        }
    }
    return true;
}

// Distinct, recognizable hashes.
uint256 SampleHash(unsigned int n) {
    uint256 hash((uint64)n + 1);
    hash.begin()[31] = (unsigned char)(0xa0 + (n & 0x0f));
    return hash;
}

CSpvNode SampleNode(unsigned int n, int32 height) {
    CSpvNode node;
    node.m_hash = SampleHash(n);
    node.m_hashPrev = SampleHash(n + 100);
    node.m_merkleRoot = SampleHash(n + 200);
    node.m_height = height;
    node.m_time = 1797465600u + n;
    node.m_bits = 0x1e0fffff;
    return node;
}

} // namespace

BB_TEST(core_block_locator_heights_short_chains) {
    BB_CHECK_EQUAL_STR(HeightsText(-1), "");
    BB_CHECK_EQUAL_STR(HeightsText(-1000), "");
    BB_CHECK_EQUAL_STR(HeightsText(0), "0");
    BB_CHECK_EQUAL_STR(HeightsText(1), "1,0");
    BB_CHECK_EQUAL_STR(HeightsText(2), "2,1,0");
    // Up to ten blocks above the first one every height is listed.
    BB_CHECK_EQUAL_STR(HeightsText(9), "9,8,7,6,5,4,3,2,1,0");
    BB_CHECK_EQUAL_STR(HeightsText(10), "10,9,8,7,6,5,4,3,2,1,0");
}

BB_TEST(core_block_locator_heights_doubling_steps) {
    // After the ten most recent heights the gaps double: 2, 4, 8 and so on.
    BB_CHECK_EQUAL_STR(HeightsText(11), "11,10,9,8,7,6,5,4,3,2,0");
    BB_CHECK_EQUAL_STR(HeightsText(12), "12,11,10,9,8,7,6,5,4,3,1,0");
    BB_CHECK_EQUAL_STR(HeightsText(13), "13,12,11,10,9,8,7,6,5,4,2,0");
    BB_CHECK_EQUAL_STR(HeightsText(100), "100,99,98,97,96,95,94,93,92,91,89,85,77,61,29,0");
    BB_CHECK_EQUAL_STR(HeightsText(1000),
                       "1000,999,998,997,996,995,994,993,992,991,"
                       "989,985,977,961,929,865,737,481,0");
}

BB_TEST(core_block_locator_heights_properties) {
    const int tips[] = { 0, 1, 9, 10, 11, 12, 100, 575, 576, 1000, 419999, 420000, 1000000,
                         INT_HIGHEST - 1, INT_HIGHEST };
    for (size_t i = 0; i < sizeof(tips) / sizeof(tips[0]); ++i) {
        BB_CHECK(WellFormed(tips[i]));
    }
    // Even the tallest chain needs far fewer entries than the wire allows:
    // ten dense ones, one per doubling, and the first block.
    std::vector<int> heights;
    LocatorHeights(INT_HIGHEST, heights);
    BB_CHECK(heights.size() <= 10 + 31 + 1);

    // The output replaces what the vector held before.
    heights.assign(5, 123);
    LocatorHeights(0, heights);
    BB_CHECK(heights.size() == 1);
    LocatorHeights(-5, heights);
    BB_CHECK(heights.empty());
}

BB_TEST(core_block_locator_null) {
    CBlockLocator locator;
    BB_CHECK(locator.IsNull());
    BB_CHECK(locator.m_have.empty());
    locator.m_have.push_back(SampleHash(0));
    BB_CHECK(!locator.IsNull());
    locator.SetNull();
    BB_CHECK(locator.IsNull());

    // An empty locator is a single zero count on the wire.
    CDataStream s;
    s << locator;
    BB_CHECK(s.Size() == 1);
    BB_CHECK(s.Data()[0] == 0);
    CBlockLocator back;
    back.m_have.push_back(SampleHash(1));
    s >> back;
    BB_CHECK(s.Good());
    BB_CHECK(back.IsNull());
}

BB_TEST(core_block_locator_serialization) {
    CBlockLocator locator;
    for (unsigned int i = 0; i < 12; ++i) {
        locator.m_have.push_back(SampleHash(i));
    }
    CDataStream s;
    s << locator;
    BB_CHECK(s.Size() == 1 + 12 * 32);

    CBlockLocator back;
    s >> back;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(back.m_have.size() == 12);
    if (back.m_have.size() == 12) {
        for (unsigned int i = 0; i < 12; ++i) {
            BB_CHECK(back.m_have[i] == locator.m_have[i]);
        }
    }

    // Cut in the middle of the last hash.
    CDataStream whole;
    whole << locator;
    CDataStream cut(whole.Data(), whole.Size() - 5);
    CBlockLocator partial;
    cut >> partial;
    BB_CHECK(!cut.Good());
    BB_CHECK(partial.IsNull());
}

BB_TEST(core_block_locator_entry_limit) {
    CBlockLocator atLimit;
    for (unsigned int i = 0; i < MAX_LOCATOR_ENTRIES; ++i) {
        atLimit.m_have.push_back(SampleHash(i));
    }
    CDataStream s;
    s << atLimit;
    CBlockLocator back;
    s >> back;
    BB_CHECK(s.Good());
    BB_CHECK(back.m_have.size() == MAX_LOCATOR_ENTRIES);

    // One entry more than a peer may send.
    CBlockLocator overLimit = atLimit;
    overLimit.m_have.push_back(SampleHash(MAX_LOCATOR_ENTRIES));
    CDataStream t;
    t << overLimit;
    CBlockLocator refused;
    t >> refused;
    BB_CHECK(!t.Good());
    BB_CHECK(refused.IsNull());
}

BB_TEST(core_spv_node_null_and_serialization) {
    CSpvNode empty;
    BB_CHECK(empty.IsNull());
    BB_CHECK(empty.m_hashPrev.IsNull());
    BB_CHECK(empty.m_merkleRoot.IsNull());
    BB_CHECK(empty.m_time == 0);
    BB_CHECK(empty.m_bits == 0);

    CSpvNode node = SampleNode(3, 77);
    BB_CHECK(!node.IsNull());
    CDataStream s;
    s << node;
    // Three hashes and three 32-bit fields.
    BB_CHECK(s.Size() == 3 * 32 + 3 * 4);

    CSpvNode back;
    s >> back;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(back.m_hash == node.m_hash);
    BB_CHECK(back.m_hashPrev == node.m_hashPrev);
    BB_CHECK(back.m_merkleRoot == node.m_merkleRoot);
    BB_CHECK(back.m_height == 77);
    BB_CHECK(back.m_time == node.m_time);
    BB_CHECK(back.m_bits == 0x1e0fffff);

    // One byte short: the stream fails and the node is left null.
    CDataStream whole;
    whole << node;
    CDataStream cut(whole.Data(), whole.Size() - 1);
    CSpvNode partial = node;
    cut >> partial;
    BB_CHECK(!cut.Good());
    BB_CHECK(partial.IsNull());

    node.SetNull();
    BB_CHECK(node.IsNull());
    BB_CHECK(node.m_merkleRoot.IsNull());
}

BB_TEST(core_spv_node_extends) {
    CSpvNode parent = SampleNode(1, 10);
    CSpvNode child = SampleNode(2, 11);
    child.m_hashPrev = parent.m_hash;
    BB_CHECK(child.Extends(parent));
    BB_CHECK(!parent.Extends(child));
    BB_CHECK(!child.Extends(child));

    // The height must be exactly one more.
    CSpvNode sameHeight = child;
    sameHeight.m_height = 10;
    BB_CHECK(!sameHeight.Extends(parent));
    CSpvNode skipped = child;
    skipped.m_height = 12;
    BB_CHECK(!skipped.Extends(parent));

    // The link must name the parent.
    CSpvNode stranger = child;
    stranger.m_hashPrev = SampleHash(50);
    BB_CHECK(!stranger.Extends(parent));

    CSpvNode nothing;
    BB_CHECK(!child.Extends(nothing));
    BB_CHECK(!nothing.Extends(parent));

    // The first block has height zero and its successor height one.
    CSpvNode first = SampleNode(7, 0);
    CSpvNode second = SampleNode(8, 1);
    second.m_hashPrev = first.m_hash;
    BB_CHECK(second.Extends(first));
}

BB_TEST(core_spv_merkle_branch_fold) {
    uint256 leaf = SampleHash(1);
    uint256 sibling = SampleHash(2);
    std::vector<uint256> branch;

    // A single transaction is its own root.
    BB_CHECK(FoldMerkleBranch(leaf, branch, 0) == leaf);

    // One level: the index bit chooses the side of the running hash.
    branch.push_back(sibling);
    BB_CHECK(FoldMerkleBranch(leaf, branch, 0) == Hash256Pair(leaf, sibling));
    BB_CHECK(FoldMerkleBranch(leaf, branch, 1) == Hash256Pair(sibling, leaf));
    BB_CHECK(FoldMerkleBranch(leaf, branch, 0) != FoldMerkleBranch(leaf, branch, 1));
    BB_CHECK(FoldMerkleBranch(leaf, branch, 0) != leaf);
}

BB_TEST(core_spv_verify_inclusion_four_leaves) {
    // A tree over four leaves, built by hand.
    uint256 leaves[4];
    for (unsigned int i = 0; i < 4; ++i) {
        leaves[i] = SampleHash(10 + i);
    }
    uint256 left = Hash256Pair(leaves[0], leaves[1]);
    uint256 right = Hash256Pair(leaves[2], leaves[3]);
    CSpvNode node = SampleNode(4, 20);
    node.m_merkleRoot = Hash256Pair(left, right);

    // Every leaf proves itself with its sibling and the opposite half.
    for (uint32 index = 0; index < 4; ++index) {
        std::vector<uint256> branch;
        branch.push_back(leaves[index ^ 1]);
        branch.push_back(index < 2 ? right : left);
        BB_CHECK(FoldMerkleBranch(leaves[index], branch, index) == node.m_merkleRoot);
        BB_CHECK(SpvVerifyInclusion(node, leaves[index], branch, index));

        // The same branch at another position proves nothing.
        BB_CHECK(!SpvVerifyInclusion(node, leaves[index], branch, index ^ 1));
        BB_CHECK(!SpvVerifyInclusion(node, leaves[index], branch, index ^ 2));
        // A position outside a tree of this depth is refused, although its
        // low bits fold to the same root.
        BB_CHECK(!SpvVerifyInclusion(node, leaves[index], branch, index + 4));
        // Another leaf with this branch fails too.
        BB_CHECK(!SpvVerifyInclusion(node, leaves[(index + 1) % 4], branch, index));

        // A shortened or lengthened branch fails.
        std::vector<uint256> shorter(branch.begin(), branch.begin() + 1);
        BB_CHECK(!SpvVerifyInclusion(node, leaves[index], shorter, index & 1));
        std::vector<uint256> longer = branch;
        longer.push_back(SampleHash(99));
        BB_CHECK(!SpvVerifyInclusion(node, leaves[index], longer, index));
    }
}

BB_TEST(core_spv_verify_inclusion_edge_cases) {
    uint256 leaf = SampleHash(30);
    std::vector<uint256> none;

    // A block with one transaction: the root is the leaf itself.
    CSpvNode single = SampleNode(5, 3);
    single.m_merkleRoot = leaf;
    BB_CHECK(SpvVerifyInclusion(single, leaf, none, 0));
    BB_CHECK(!SpvVerifyInclusion(single, leaf, none, 1));
    BB_CHECK(!SpvVerifyInclusion(single, SampleHash(31), none, 0));

    // Nothing is included in a null node.
    CSpvNode nothing;
    BB_CHECK(!SpvVerifyInclusion(nothing, uint256(), none, 0));

    // A branch deeper than the position has bits is refused outright.
    std::vector<uint256> deep(33, SampleHash(40));
    BB_CHECK(!SpvVerifyInclusion(single, leaf, deep, 0));
}
// drop version message parse
// fix wallet key encryption
// drop OpenSSL RAND seeding
// trim addr relay
// split version message parse
// harden key pool refill during reindex
