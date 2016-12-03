#include "core_amount.h"

#include "util_log.h"

namespace {

const int DECIMAL_BASE = 10;
const char DECIMAL_POINT = '.';

// Digits always shown after the decimal point.
const size_t MIN_SHOWN_DECIMALS = 2;

// After this many halvings the shift would exceed the width of an amount.
const int MAX_HALVINGS = 64;

bool IsDigit(char c) {
    return c >= '0' && c <= '9';
}

} // namespace

bool MoneyRange(int64 amount) {
    return amount >= 0 && amount <= MAX_MONEY;
}

std::string FormatMoney(int64 amount) {
    // Work on the magnitude; -(amount + 1) + 1 is safe for the smallest value.
    bool negative = amount < 0;
    uint64 magnitude = negative ? (uint64)(-(amount + 1)) + 1 : (uint64)amount;
    uint64 whole = magnitude / (uint64)COIN;
    uint64 fraction = magnitude % (uint64)COIN;

    std::string decimals = StrFormat("%08llu", (unsigned long long)fraction);
    size_t keep = decimals.size();
    while (keep > MIN_SHOWN_DECIMALS && decimals[keep - 1] == '0') {
        --keep;
    }
    decimals.erase(keep);

    std::string text = negative ? "-" : "";
    text += StrFormat("%llu", (unsigned long long)whole);
    text += DECIMAL_POINT;
    text += decimals;
    return text;
}

bool ParseMoney(const std::string& text, int64* amount) {
    if (amount == NULL || text.empty()) {
        return false;
    }
    const int64 maxWhole = MAX_MONEY / COIN;

    // Whole part: at least one digit.
    size_t pos = 0;
    int64 whole = 0;
    while (pos < text.size() && IsDigit(text[pos])) {
        whole = whole * DECIMAL_BASE + (text[pos] - '0');
        // Checked on every digit so that a long run cannot overflow.
        if (whole > maxWhole) {
            return false;
        }
        ++pos;
    }
    if (pos == 0) {
        return false;
    }

    // Optional fraction: a point followed by one to eight digits.
    int64 fraction = 0;
    if (pos < text.size()) {
        if (text[pos] != DECIMAL_POINT) {
            return false;
        }
        ++pos;
        int digits = 0;
        while (pos < text.size() && IsDigit(text[pos])) {
            if (digits >= COIN_DECIMALS) {
                return false;
            }
            fraction = fraction * DECIMAL_BASE + (text[pos] - '0');
            ++digits;
            ++pos;
        }
        if (digits == 0 || pos != text.size()) {
            return false;
        }
        for (; digits < COIN_DECIMALS; ++digits) {
            fraction *= DECIMAL_BASE;
        }
    }

    int64 value = whole * COIN + fraction;
    if (!MoneyRange(value)) {
        return false;
    }
    *amount = value;
    return true;
}

int64 GetBlockSubsidy(int height, const CChainParams& params) {
    if (height < 0) {
        return 0;
    }
    if (params.m_halvingInterval <= 0) {
        return params.m_initialSubsidy;
    }
    int halvings = height / params.m_halvingInterval;
    if (halvings >= MAX_HALVINGS) {
        return 0;
    }
    return params.m_initialSubsidy >> halvings;
}
// tighten key pool refill
// inline shutdown sequence on shutdown
// refactor RPC error codes
// optimize ban score accounting
// harden addr relay in the RPC path
