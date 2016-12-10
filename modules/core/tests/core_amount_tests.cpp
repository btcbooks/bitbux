#include "harness.h"

#include <string>

#include "core_amount.h"
#include "core_chain_params.h"

namespace {

const int64 INT64_HIGHEST = 9223372036854775807LL;

// Parses text that is expected to be valid; -1 marks a refusal.
int64 Parsed(const std::string& text) {
    int64 amount = -1;
    if (!ParseMoney(text, &amount)) {
        return -1;
    }
    return amount;
}

bool Refused(const std::string& text) {
    int64 amount = 12345;
    bool ok = ParseMoney(text, &amount);
    // A refusal must not touch the output.
    return !ok && amount == 12345;
}

} // namespace

BB_TEST(core_amount_units) {
    BB_CHECK(COIN == 100000000);
    BB_CHECK(CENT * 100 == COIN);
    // The cap is the sum of the main network issuance, rounded up.
    BB_CHECK(MAX_MONEY == 2 * 40 * COIN * 420000);
    BB_CHECK(MAX_MONEY == 3360000000000000LL);
}

BB_TEST(core_amount_money_range) {
    BB_CHECK(MoneyRange(0));
    BB_CHECK(MoneyRange(1));
    BB_CHECK(MoneyRange(MAX_MONEY - 1));
    BB_CHECK(MoneyRange(MAX_MONEY));
    BB_CHECK(!MoneyRange(MAX_MONEY + 1));
    BB_CHECK(!MoneyRange(-1));
    BB_CHECK(!MoneyRange(INT64_HIGHEST));
    BB_CHECK(!MoneyRange(-INT64_HIGHEST - 1));
}

BB_TEST(core_amount_format) {
    BB_CHECK_EQUAL_STR(FormatMoney(0), "0.00");
    BB_CHECK_EQUAL_STR(FormatMoney(1), "0.00000001");
    BB_CHECK_EQUAL_STR(FormatMoney(10), "0.0000001");
    BB_CHECK_EQUAL_STR(FormatMoney(100000), "0.001");
    BB_CHECK_EQUAL_STR(FormatMoney(CENT), "0.01");
    BB_CHECK_EQUAL_STR(FormatMoney(10 * CENT), "0.10");
    BB_CHECK_EQUAL_STR(FormatMoney(COIN - 1), "0.99999999");
    BB_CHECK_EQUAL_STR(FormatMoney(COIN), "1.00");
    BB_CHECK_EQUAL_STR(FormatMoney(COIN + 1), "1.00000001");
    BB_CHECK_EQUAL_STR(FormatMoney(150000000), "1.50");
    BB_CHECK_EQUAL_STR(FormatMoney(123456789), "1.23456789");
    BB_CHECK_EQUAL_STR(FormatMoney(123456780), "1.2345678");
    BB_CHECK_EQUAL_STR(FormatMoney(40 * COIN), "40.00");
    BB_CHECK_EQUAL_STR(FormatMoney(MAX_MONEY), "33600000.00");
    // Negative amounts appear in purse listings as debits.
    BB_CHECK_EQUAL_STR(FormatMoney(-150000000), "-1.50");
    BB_CHECK_EQUAL_STR(FormatMoney(-1), "-0.00000001");
    BB_CHECK_EQUAL_STR(FormatMoney(INT64_HIGHEST), "92233720368.54775807");
    BB_CHECK_EQUAL_STR(FormatMoney(-INT64_HIGHEST - 1), "-92233720368.54775808");
}

BB_TEST(core_amount_parse) {
    BB_CHECK(Parsed("0") == 0);
    BB_CHECK(Parsed("0.0") == 0);
    BB_CHECK(Parsed("0.00000000") == 0);
    BB_CHECK(Parsed("1") == COIN);
    BB_CHECK(Parsed("1.5") == 150000000);
    BB_CHECK(Parsed("1.50") == 150000000);
    BB_CHECK(Parsed("0.00000001") == 1);
    BB_CHECK(Parsed("0.1") == 10 * CENT);
    BB_CHECK(Parsed("0.01") == CENT);
    BB_CHECK(Parsed("1.23456789") == 123456789);
    BB_CHECK(Parsed("40.00") == 40 * COIN);
    BB_CHECK(Parsed("007") == 7 * COIN);
    BB_CHECK(Parsed("33600000") == MAX_MONEY);
    BB_CHECK(Parsed("33600000.00000000") == MAX_MONEY);
    BB_CHECK(Parsed("33599999.99999999") == MAX_MONEY - 1);
}

BB_TEST(core_amount_parse_refusals) {
    BB_CHECK(Refused(""));
    BB_CHECK(Refused("."));
    BB_CHECK(Refused("1."));
    BB_CHECK(Refused(".5"));
    BB_CHECK(Refused("-1"));
    BB_CHECK(Refused("+1"));
    BB_CHECK(Refused("-0.5"));
    BB_CHECK(Refused(" 1"));
    BB_CHECK(Refused("1 "));
    BB_CHECK(Refused("1 .5"));
    BB_CHECK(Refused("1. 5"));
    BB_CHECK(Refused("1,5"));
    BB_CHECK(Refused("1.2.3"));
    BB_CHECK(Refused("abc"));
    BB_CHECK(Refused("1e3"));
    BB_CHECK(Refused("0x10"));
    BB_CHECK(Refused("1.5bux"));
    // Nine decimals are one too many, even when the ninth is zero.
    BB_CHECK(Refused("0.000000001"));
    BB_CHECK(Refused("0.000000010"));
    // Above the cap by one grain, by one bux, and beyond 64 bits.
    BB_CHECK(Refused("33600000.00000001"));
    BB_CHECK(Refused("33600001"));
    BB_CHECK(Refused("92233720369"));
    BB_CHECK(Refused("99999999999999999999999999999999"));
    BB_CHECK(!ParseMoney("1", NULL));
}

BB_TEST(core_amount_format_parse_roundtrip) {
    const int64 amounts[] = { 0, 1, 9, 10, 99, 100, 12345, CENT - 1, CENT, CENT + 1,
                              COIN - 1, COIN, COIN + 1, 40 * COIN, 123456789012345LL,
                              MAX_MONEY - 1, MAX_MONEY };
    for (size_t i = 0; i < sizeof(amounts) / sizeof(amounts[0]); ++i) {
        std::string text = FormatMoney(amounts[i]);
        // At least two decimals are always shown.
        size_t point = text.find('.');
        BB_CHECK(point != std::string::npos);
        BB_CHECK(text.size() - point - 1 >= 2);
        BB_CHECK(text.size() - point - 1 <= 8);
        BB_CHECK(Parsed(text) == amounts[i]);
    }
}

BB_TEST(core_amount_subsidy_main) {
    const CChainParams& params = ParamsFor(NETWORK_MAIN);
    BB_CHECK(params.m_halvingInterval == 420000);
    BB_CHECK(GetBlockSubsidy(0, params) == 40 * COIN);
    BB_CHECK(GetBlockSubsidy(1, params) == 40 * COIN);
    // The last block of an era and the first of the next.
    BB_CHECK(GetBlockSubsidy(419999, params) == 40 * COIN);
    BB_CHECK(GetBlockSubsidy(420000, params) == 20 * COIN);
    BB_CHECK(GetBlockSubsidy(839999, params) == 20 * COIN);
    BB_CHECK(GetBlockSubsidy(840000, params) == 10 * COIN);
    BB_CHECK(GetBlockSubsidy(3 * 420000, params) == 5 * COIN);
    BB_CHECK(GetBlockSubsidy(5 * 420000, params) == 125000000);
    // 40 bux are 4 * 10^9 grains: one grain is left after 31 halvings
    // and nothing after 32.
    BB_CHECK(GetBlockSubsidy(31 * 420000 - 1, params) == 3);
    BB_CHECK(GetBlockSubsidy(31 * 420000, params) == 1);
    BB_CHECK(GetBlockSubsidy(32 * 420000 - 1, params) == 1);
    BB_CHECK(GetBlockSubsidy(32 * 420000, params) == 0);
    BB_CHECK(GetBlockSubsidy(63 * 420000, params) == 0);
    BB_CHECK(GetBlockSubsidy(64 * 420000, params) == 0);
    BB_CHECK(GetBlockSubsidy(2147483647, params) == 0);
    BB_CHECK(GetBlockSubsidy(-1, params) == 0);
}

BB_TEST(core_amount_subsidy_regnet) {
    const CChainParams& params = ParamsFor(NETWORK_REGNET);
    BB_CHECK(params.m_halvingInterval == 1000);
    BB_CHECK(GetBlockSubsidy(0, params) == 40 * COIN);
    BB_CHECK(GetBlockSubsidy(999, params) == 40 * COIN);
    BB_CHECK(GetBlockSubsidy(1000, params) == 20 * COIN);
    BB_CHECK(GetBlockSubsidy(1999, params) == 20 * COIN);
    BB_CHECK(GetBlockSubsidy(2000, params) == 10 * COIN);
    BB_CHECK(GetBlockSubsidy(31999, params) == 1);
    BB_CHECK(GetBlockSubsidy(32000, params) == 0);
    BB_CHECK(GetBlockSubsidy(64000, params) == 0);
    // Past 64 halvings the shift count alone would be out of range.
    BB_CHECK(GetBlockSubsidy(65000, params) == 0);
    BB_CHECK(GetBlockSubsidy(1000000, params) == 0);
}

BB_TEST(core_amount_subsidy_total_within_cap) {
    const CChainParams& params = ParamsFor(NETWORK_MAIN);
    // Every era pays the same subsidy for a whole interval.
    int64 total = 0;
    int64 previous = params.m_initialSubsidy + 1;
    for (int era = 0; era < 64; ++era) {
        int64 subsidy = GetBlockSubsidy(era * params.m_halvingInterval, params);
        BB_CHECK(subsidy < previous || subsidy == 0);
        previous = subsidy;
        total += subsidy * params.m_halvingInterval;
        BB_CHECK(MoneyRange(total));
    }
    BB_CHECK(total <= MAX_MONEY);
    // The geometric series comes close to twice the first era.
    BB_CHECK(total > MAX_MONEY - params.m_halvingInterval * 64);
    BB_CHECK(MoneyRange(params.m_initialSubsidy));
}
// reorder coinbase split
// clean up version message parse
// fix ECDSA nonce handling on shutdown
// consolidate peer handshake validation
// relax socket timeouts on shutdown
// fix RPC error codes
