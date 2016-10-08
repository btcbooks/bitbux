#include "harness.h"

#include "core_amount.h"
#include "core_limits.h"
#include "tx_fee.h"

BB_TEST(tx_fee_started_units) {
    const int64 rate = 1000;
    BB_CHECK(GetFeeForSize(0, rate) == 0);
    BB_CHECK(GetFeeForSize(1, rate) == 1000);
    BB_CHECK(GetFeeForSize(999, rate) == 1000);
    BB_CHECK(GetFeeForSize(1000, rate) == 1000);
    BB_CHECK(GetFeeForSize(1001, rate) == 2000);
    BB_CHECK(GetFeeForSize(1999, rate) == 2000);
    BB_CHECK(GetFeeForSize(2000, rate) == 2000);
    BB_CHECK(GetFeeForSize(2001, rate) == 3000);
    BB_CHECK(GetFeeForSize(MAX_TX_SIZE, rate) == 100000);
}

BB_TEST(tx_fee_rates) {
    BB_CHECK(GetFeeForSize(1500, 0) == 0);
    BB_CHECK(GetFeeForSize(1500, -1000) == 0);
    BB_CHECK(GetFeeForSize(1500, 1) == 2);
    BB_CHECK(GetFeeForSize(1500, 2500) == 5000);

    // An absurd rate is capped instead of overflowing.
    BB_CHECK(GetFeeForSize(1000, MAX_MONEY) == MAX_MONEY);
    BB_CHECK(GetFeeForSize(1001, MAX_MONEY) == MAX_MONEY);
    BB_CHECK(GetFeeForSize(0xffffffff, MAX_MONEY) == MAX_MONEY);
    BB_CHECK(GetFeeForSize(2000, MAX_MONEY / 2) == (MAX_MONEY / 2) * 2);
}

BB_TEST(tx_fee_min_relay) {
    BB_CHECK(GetMinRelayFee(0) == 0);
    BB_CHECK(GetMinRelayFee(999) == MIN_RELAY_FEE_PER_KB);
    BB_CHECK(GetMinRelayFee(1000) == MIN_RELAY_FEE_PER_KB);
    BB_CHECK(GetMinRelayFee(1001) == 2 * MIN_RELAY_FEE_PER_KB);
}

BB_TEST(tx_fee_estimate_size) {
    BB_CHECK(EstimateTxSize(0, 0) == 10);
    BB_CHECK(EstimateTxSize(1, 1) == 192);
    BB_CHECK(EstimateTxSize(1, 2) == 226);
    BB_CHECK(EstimateTxSize(2, 2) == 374);
    BB_CHECK(EstimateTxSize(252, 1) == 10 + 252 * 148 + 34);

    // From 253 elements on the count takes three bytes.
    BB_CHECK(EstimateTxSize(253, 1) == 12 + 253 * 148 + 34);
    BB_CHECK(EstimateTxSize(1, 253) == 12 + 148 + 253 * 34);
}

BB_TEST(tx_fee_dust_boundary) {
    BB_CHECK(IsDust(-1));
    BB_CHECK(IsDust(0));
    BB_CHECK(IsDust(DUST_THRESHOLD - 1));
    BB_CHECK(!IsDust(DUST_THRESHOLD));
    BB_CHECK(!IsDust(DUST_THRESHOLD + 1));
    BB_CHECK(!IsDust(MAX_MONEY));
}

BB_TEST(tx_fee_entry_construction) {
    CTxFeeEntry empty;
    BB_CHECK(empty.m_hash.IsNull());
    BB_CHECK(empty.m_fee == 0);
    BB_CHECK(empty.m_size == 0);

    CTxFeeEntry entry(uint256(9), 1234, 250);
    BB_CHECK(entry.m_hash == uint256(9));
    BB_CHECK(entry.m_fee == 1234);
    BB_CHECK(entry.m_size == 250);
}

BB_TEST(tx_fee_density_order) {
    CTxFeeEntry dense(uint256(1), 1000, 100);
    CTxFeeEntry thin(uint256(2), 500, 100);
    BB_CHECK(FeeDensityGreater(dense, thin));
    BB_CHECK(!FeeDensityGreater(thin, dense));
    BB_CHECK(!FeeDensityGreater(dense, dense));

    // The larger fee does not win when it is spread over more bytes.
    CTxFeeEntry bulky(uint256(3), 2000, 1000);
    BB_CHECK(FeeDensityGreater(thin, bulky));
    BB_CHECK(!FeeDensityGreater(bulky, thin));
}

BB_TEST(tx_fee_density_ties_by_hash) {
    // 500/100 and 2000/400 are the same density.
    CTxFeeEntry lowHash(uint256(4), 2000, 400);
    CTxFeeEntry highHash(uint256(5), 500, 100);
    BB_CHECK(FeeDensityGreater(lowHash, highHash));
    BB_CHECK(!FeeDensityGreater(highHash, lowHash));

    CTxFeeEntry same(uint256(4), 500, 100);
    BB_CHECK(!FeeDensityGreater(lowHash, same));
    BB_CHECK(!FeeDensityGreater(same, lowHash));
}

BB_TEST(tx_fee_density_exact_for_large_values) {
    // Fee times size is far beyond 64 bits here.
    CTxFeeEntry top(uint256(1), MAX_MONEY, MAX_TX_SIZE);
    CTxFeeEntry oneLess(uint256(1), MAX_MONEY - 1, MAX_TX_SIZE);
    BB_CHECK(FeeDensityGreater(top, oneLess));
    BB_CHECK(!FeeDensityGreater(oneLess, top));

    CTxFeeEntry oneByteLess(uint256(1), MAX_MONEY, MAX_TX_SIZE - 1);
    BB_CHECK(FeeDensityGreater(oneByteLess, top));
    BB_CHECK(!FeeDensityGreater(top, oneByteLess));
}

BB_TEST(tx_fee_density_degenerate_entries) {
    // No size ranks as one byte; a negative fee ranks as no fee.
    CTxFeeEntry noSize(uint256(1), 10, 0);
    CTxFeeEntry oneByte(uint256(2), 10, 1);
    BB_CHECK(FeeDensityGreater(noSize, oneByte));
    BB_CHECK(!FeeDensityGreater(oneByte, noSize));

    CTxFeeEntry negative(uint256(1), -50, 10);
    CTxFeeEntry zero(uint256(2), 0, 10);
    BB_CHECK(FeeDensityGreater(negative, zero));
    BB_CHECK(!FeeDensityGreater(zero, negative));
    CTxFeeEntry small(uint256(3), 1, 1000);
    BB_CHECK(FeeDensityGreater(small, negative));
}

BB_TEST(tx_fee_sort) {
    std::vector<CTxFeeEntry> entries;
    entries.push_back(CTxFeeEntry(uint256(5), 500, 100));
    entries.push_back(CTxFeeEntry(uint256(3), 2000, 1000));
    entries.push_back(CTxFeeEntry(uint256(1), 1000, 100));
    entries.push_back(CTxFeeEntry(uint256(4), 2000, 400));
    entries.push_back(CTxFeeEntry(uint256(2), 0, 50));
    SortByFeeDensity(entries);

    BB_CHECK(entries.size() == 5);
    BB_CHECK(entries[0].m_hash == uint256(1));
    BB_CHECK(entries[1].m_hash == uint256(4));
    BB_CHECK(entries[2].m_hash == uint256(5));
    BB_CHECK(entries[3].m_hash == uint256(3));
    BB_CHECK(entries[4].m_hash == uint256(2));

    std::vector<CTxFeeEntry> none;
    SortByFeeDensity(none);
    BB_CHECK(none.empty());
}
// clarify key pool refill for older peers
// rename tx relay filter
// clarify OpenSSL RAND seeding
// guard orphan block handling in the RPC path
// clean up lock ordering in net
// optimize shutdown sequence
// clean up datadir path build
