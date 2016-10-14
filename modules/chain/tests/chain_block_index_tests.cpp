#include "harness.h"

#include <vector>

#include "core_limits.h"
#include "block_header.h"
#include "chain_block_index.h"
#include "chain_chain.h"
#include "chain_locator.h"

namespace {

// Number of nodes in the longest hand-built branch of these tests.
const int LONG_BRANCH_LENGTH = 12;

// Links a node behind a parent and gives it a timestamp.
void LinkNode(CBlockIndex& node, CBlockIndex* prev, uint32 time) {
    node.m_prev = prev;
    node.m_height = prev != NULL ? prev->m_height + 1 : 0;
    node.m_time = time;
    node.m_hash = uint256((uint64)time);
}

} // namespace

BB_TEST(chain_block_index_default_is_empty) {
    CBlockIndex node;
    BB_CHECK(node.m_hash.IsNull());
    BB_CHECK(node.m_prev == NULL);
    BB_CHECK(node.m_next == NULL);
    BB_CHECK(node.m_height == 0);
    BB_CHECK(node.m_chainWork.IsZero());
    BB_CHECK(node.m_time == 0);
    BB_CHECK(node.m_bits == 0);
}

BB_TEST(chain_block_index_median_time_single_block) {
    CBlockIndex node;
    LinkNode(node, NULL, 100);
    BB_CHECK(node.GetMedianTimePast() == 100);
}

BB_TEST(chain_block_index_median_time_unsorted) {
    // Timestamps need not grow along the chain; the median sorts them.
    CBlockIndex a;
    CBlockIndex b;
    CBlockIndex c;
    LinkNode(a, NULL, 10);
    LinkNode(b, &a, 30);
    LinkNode(c, &b, 20);
    BB_CHECK(c.GetMedianTimePast() == 20);
    // With two values the upper one is the median.
    BB_CHECK(b.GetMedianTimePast() == 30);
}

BB_TEST(chain_block_index_median_time_uses_limited_span) {
    // Timestamps 1..12: the last node looks at 2..12 only, median 7.
    std::vector<CBlockIndex> nodes((size_t)LONG_BRANCH_LENGTH);
    for (int i = 0; i < LONG_BRANCH_LENGTH; ++i) {
        LinkNode(nodes[(size_t)i], i > 0 ? &nodes[(size_t)i - 1] : NULL, (uint32)(i + 1));
    }
    BB_CHECK(MEDIAN_TIME_SPAN == 11);
    BB_CHECK(nodes[(size_t)LONG_BRANCH_LENGTH - 1].GetMedianTimePast() == 7);
    // One node earlier the window is 1..11, median 6.
    BB_CHECK(nodes[(size_t)LONG_BRANCH_LENGTH - 2].GetMedianTimePast() == 6);
}

BB_TEST(chain_block_index_ancestor_lookup) {
    std::vector<CBlockIndex> nodes((size_t)LONG_BRANCH_LENGTH);
    for (int i = 0; i < LONG_BRANCH_LENGTH; ++i) {
        LinkNode(nodes[(size_t)i], i > 0 ? &nodes[(size_t)i - 1] : NULL, (uint32)(i + 1));
    }
    const CBlockIndex& tip = nodes[(size_t)LONG_BRANCH_LENGTH - 1];
    BB_CHECK(tip.GetAncestor(0) == &nodes[0]);
    BB_CHECK(tip.GetAncestor(5) == &nodes[5]);
    BB_CHECK(tip.GetAncestor(tip.m_height) == &tip);
    BB_CHECK(tip.GetAncestor(tip.m_height + 1) == NULL);
    BB_CHECK(tip.GetAncestor(-1) == NULL);
    BB_CHECK(nodes[0].GetAncestor(0) == &nodes[0]);
    BB_CHECK(nodes[0].GetAncestor(1) == NULL);
}

BB_TEST(chain_block_index_header_round_trip) {
    CBlockIndex parent;
    LinkNode(parent, NULL, 50);

    CBlockHeader header;
    header.m_version = BLOCK_CURRENT_VERSION;
    header.m_hashPrev = parent.m_hash;
    header.m_merkleRoot = uint256((uint64)77);
    header.m_time = 1234;
    header.m_bits = 0x207fffff;
    header.m_nonce = 99;

    CBlockIndex node;
    node.SetHeader(header, uint256((uint64)4242));
    node.m_prev = &parent;
    node.m_height = 1;
    node.m_file = 3;
    node.m_blockPos = 808;

    BB_CHECK(node.m_hash == uint256((uint64)4242));
    CBlockHeader back = node.GetHeader();
    BB_CHECK(back.m_version == header.m_version);
    BB_CHECK(back.m_hashPrev == header.m_hashPrev);
    BB_CHECK(back.m_merkleRoot == header.m_merkleRoot);
    BB_CHECK(back.m_time == header.m_time);
    BB_CHECK(back.m_bits == header.m_bits);
    BB_CHECK(back.m_nonce == header.m_nonce);

    CDiskBlockIndex disk = node.ToDisk();
    BB_CHECK(disk.m_hashPrev == parent.m_hash);
    BB_CHECK(disk.m_height == 1);
    BB_CHECK(disk.m_file == 3);
    BB_CHECK(disk.m_blockPos == 808);
    BB_CHECK(disk.m_version == header.m_version);
    BB_CHECK(disk.m_merkleRoot == header.m_merkleRoot);
    BB_CHECK(disk.m_time == 1234);
    BB_CHECK(disk.m_bits == 0x207fffff);
    BB_CHECK(disk.m_nonce == 99);

    // A node without a parent reports the null previous hash.
    BB_CHECK(parent.GetHeader().m_hashPrev.IsNull());
    BB_CHECK(parent.ToDisk().m_hashPrev.IsNull());
    BB_CHECK(!node.ToString().empty());
}

BB_TEST(chain_chain_empty) {
    CChain chain;
    BB_CHECK(chain.Tip() == NULL);
    BB_CHECK(chain.Height() == -1);
    BB_CHECK(chain.At(0) == NULL);
    BB_CHECK(chain.At(-1) == NULL);
    BB_CHECK(!chain.Contains(NULL));
}

BB_TEST(chain_chain_set_tip_follows_branches) {
    // a0 - a1 - a2 - a3
    //        \- b2 - b3 - b4
    CBlockIndex a0;
    CBlockIndex a1;
    CBlockIndex a2;
    CBlockIndex a3;
    CBlockIndex b2;
    CBlockIndex b3;
    CBlockIndex b4;
    LinkNode(a0, NULL, 1);
    LinkNode(a1, &a0, 2);
    LinkNode(a2, &a1, 3);
    LinkNode(a3, &a2, 4);
    LinkNode(b2, &a1, 5);
    LinkNode(b3, &b2, 6);
    LinkNode(b4, &b3, 7);

    CChain chain;
    chain.SetTip(&a3);
    BB_CHECK(chain.Tip() == &a3);
    BB_CHECK(chain.Height() == 3);
    BB_CHECK(chain.At(0) == &a0);
    BB_CHECK(chain.At(2) == &a2);
    BB_CHECK(chain.At(4) == NULL);
    BB_CHECK(chain.Contains(&a2));
    BB_CHECK(!chain.Contains(&b2));
    BB_CHECK(a0.m_next == &a1);
    BB_CHECK(a1.m_next == &a2);
    BB_CHECK(a2.m_next == &a3);
    BB_CHECK(a3.m_next == NULL);

    // Switching to the longer branch rewrites everything above a1.
    chain.SetTip(&b4);
    BB_CHECK(chain.Tip() == &b4);
    BB_CHECK(chain.Height() == 4);
    BB_CHECK(chain.At(1) == &a1);
    BB_CHECK(chain.At(2) == &b2);
    BB_CHECK(chain.Contains(&b3));
    BB_CHECK(!chain.Contains(&a2));
    BB_CHECK(!chain.Contains(&a3));
    BB_CHECK(a0.m_next == &a1);
    BB_CHECK(a1.m_next == &b2);
    BB_CHECK(b2.m_next == &b3);
    BB_CHECK(b3.m_next == &b4);
    BB_CHECK(b4.m_next == NULL);
    BB_CHECK(a2.m_next == NULL);
    BB_CHECK(a3.m_next == NULL);

    // Shortening the chain detaches what is cut off.
    chain.SetTip(&a1);
    BB_CHECK(chain.Height() == 1);
    BB_CHECK(a0.m_next == &a1);
    BB_CHECK(a1.m_next == NULL);
    BB_CHECK(b2.m_next == NULL);
    BB_CHECK(b3.m_next == NULL);
    BB_CHECK(!chain.Contains(&b2));

    // Setting the same tip again changes nothing.
    chain.SetTip(&a1);
    BB_CHECK(chain.Height() == 1);
    BB_CHECK(a0.m_next == &a1);

    chain.SetTip(NULL);
    BB_CHECK(chain.Tip() == NULL);
    BB_CHECK(chain.Height() == -1);
    BB_CHECK(a0.m_next == NULL);
}

BB_TEST(chain_locator_common_ancestor) {
    CBlockIndex a0;
    CBlockIndex a1;
    CBlockIndex a2;
    CBlockIndex a3;
    CBlockIndex b2;
    CBlockIndex b3;
    CBlockIndex b4;
    LinkNode(a0, NULL, 1);
    LinkNode(a1, &a0, 2);
    LinkNode(a2, &a1, 3);
    LinkNode(a3, &a2, 4);
    LinkNode(b2, &a1, 5);
    LinkNode(b3, &b2, 6);
    LinkNode(b4, &b3, 7);

    BB_CHECK(FindCommonAncestor(&a3, &b4) == &a1);
    BB_CHECK(FindCommonAncestor(&b4, &a3) == &a1);
    BB_CHECK(FindCommonAncestor(&a3, &a1) == &a1);
    BB_CHECK(FindCommonAncestor(&a3, &a3) == &a3);
    BB_CHECK(FindCommonAncestor(&a2, &b2) == &a1);
    BB_CHECK(FindCommonAncestor(&a0, &b4) == &a0);
    BB_CHECK(FindCommonAncestor(NULL, &a3) == NULL);
    BB_CHECK(FindCommonAncestor(&a3, NULL) == NULL);

    // Two trees without a shared root have no common ancestor.
    CBlockIndex other;
    LinkNode(other, NULL, 8);
    BB_CHECK(FindCommonAncestor(&a3, &other) == NULL);
}
// tidy RPC error codes
// drop key pool refill
// guard signal handlers
// rework signal handlers
// clarify RPC error codes
// document block index lookup
// refactor hd key derivation
// trim chain reorg walk in the RPC path
