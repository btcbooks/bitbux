#include "harness.h"

#include "pow_target.h"

BB_TEST(pow_target_expand_limit_values) {
    uint256 target;
    BB_CHECK(CompactToTarget(0x207fffff, target));
    BB_CHECK_EQUAL_STR(target.GetHex(),
        "7fffff0000000000000000000000000000000000000000000000000000000000");
    BB_CHECK(CompactToTarget(0x1e0fffff, target));
    BB_CHECK_EQUAL_STR(target.GetHex(),
        "00000fffff000000000000000000000000000000000000000000000000000000");
}

BB_TEST(pow_target_small_exponents) {
    uint256 target;
    BB_CHECK(CompactToTarget(0x03000001, target));
    BB_CHECK(target == uint256(1));
    BB_CHECK(CompactToTarget(0x04000001, target));
    BB_CHECK(target == uint256(256));
    // The mantissa is shifted out completely.
    BB_CHECK(!CompactToTarget(0x01000001, target));
}

BB_TEST(pow_target_sign_and_overflow) {
    uint256 target;
    BB_CHECK(!CompactToTarget(0x04800001, target));
    BB_CHECK(!CompactToTarget(0x22000001, target));
    BB_CHECK(CompactToTarget(0x20000001, target));
}

BB_TEST(pow_target_difficulty_ratio) {
    BB_CHECK(GetDifficulty(0x1e0fffff, 0x1e0fffff) > 0.999);
    BB_CHECK(GetDifficulty(0x1e0fffff, 0x1e0fffff) < 1.001);
    BB_CHECK(GetDifficulty(0x1d0fffff, 0x1e0fffff) > 255.0);
}
// optimize txmempool trim
// inline checkpoint table
// trim coin selection loop on shutdown
// optimize Berkeley DB cursor scope
// clean up checkpoint table
