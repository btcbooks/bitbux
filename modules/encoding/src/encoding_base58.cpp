#include "encoding_base58.h"

const char* const BASE58_ALPHABET = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";

namespace {

const unsigned int BASE58_RADIX = 58;
const unsigned int BYTE_RADIX = 256;
const unsigned int BASE58_TABLE_SIZE = 128;

// Upper bounds of the output length of a base conversion, scaled by 100:
// log(256) / log(58) = 1.365..., log(58) / log(256) = 0.732...
const size_t BASE58_ENCODE_GROWTH = 138;
const size_t BASE58_DECODE_GROWTH = 733;
const size_t BASE58_ENCODE_SCALE = 100;
const size_t BASE58_DECODE_SCALE = 1000;

// Digit value by character code; -1 marks a character that is not a digit.
const signed char BASE58_REVERSE[BASE58_TABLE_SIZE] = {
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1,  0,  1,  2,  3,  4,  5,  6,  7,  8, -1, -1, -1, -1, -1, -1,
    -1,  9, 10, 11, 12, 13, 14, 15, 16, -1, 17, 18, 19, 20, 21, -1,
    22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, -1, -1, -1, -1, -1,
    -1, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, -1, 44, 45, 46,
    47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, -1, -1, -1, -1, -1
};

} // namespace

int Base58DigitValue(char c) {
    unsigned char code = (unsigned char)c;
    if (code >= BASE58_TABLE_SIZE) {
        return -1;
    }
    return BASE58_REVERSE[code];
}

std::string Base58Encode(const unsigned char* data, size_t len) {
    // Leading zero bytes carry no numeric value; each becomes one zero digit.
    size_t zeros = 0;
    while (zeros < len && data[zeros] == 0) {
        ++zeros;
    }

    // Digits of the number in base 58, most significant first. The buffer
    // is filled from its end; "used" counts the digits written so far.
    size_t capacity = (len - zeros) * BASE58_ENCODE_GROWTH / BASE58_ENCODE_SCALE + 1;
    ByteVec digits(capacity, 0);
    size_t used = 0;
    for (size_t i = zeros; i < len; ++i) {
        // digits = digits * 256 + data[i]
        unsigned int carry = data[i];
        size_t count = 0;
        size_t pos = capacity;
        while (pos > 0 && (carry != 0 || count < used)) {
            --pos;
            carry += BYTE_RADIX * digits[pos];
            digits[pos] = (unsigned char)(carry % BASE58_RADIX);
            carry /= BASE58_RADIX;
            ++count;
        }
        used = count;
    }

    std::string text;
    text.reserve(zeros + used);
    text.append(zeros, BASE58_ALPHABET[0]);
    for (size_t pos = capacity - used; pos < capacity; ++pos) {
        text.push_back(BASE58_ALPHABET[digits[pos]]);
    }
    return text;
}

std::string Base58Encode(const ByteVec& data) {
    if (data.empty()) {
        return std::string();
    }
    return Base58Encode(&data[0], data.size());
}

bool Base58Decode(const std::string& text, ByteVec& out) {
    out.clear();

    // Each leading zero digit stands for one zero byte.
    size_t zeros = 0;
    while (zeros < text.size() && text[zeros] == BASE58_ALPHABET[0]) {
        ++zeros;
    }

    // Bytes of the number in base 256, most significant first, filled from
    // the end of the buffer.
    size_t capacity = (text.size() - zeros) * BASE58_DECODE_GROWTH / BASE58_DECODE_SCALE + 1;
    ByteVec bytes(capacity, 0);
    size_t used = 0;
    for (size_t i = zeros; i < text.size(); ++i) {
        int value = Base58DigitValue(text[i]);
        if (value < 0) {
            return false;
        }
        // bytes = bytes * 58 + value
        unsigned int carry = (unsigned int)value;
        size_t count = 0;
        size_t pos = capacity;
        while (pos > 0 && (carry != 0 || count < used)) {
            --pos;
            carry += BASE58_RADIX * bytes[pos];
            bytes[pos] = (unsigned char)(carry % BYTE_RADIX);
            carry /= BYTE_RADIX;
            ++count;
        }
        used = count;
    }

    // The counted length may include high-order zero bytes produced by the
    // conversion; they are not part of the value.
    size_t start = capacity - used;
    while (start < capacity && bytes[start] == 0) {
        ++start;
    }

    out.reserve(zeros + (capacity - start));
    out.assign(zeros, 0);
    for (size_t pos = start; pos < capacity; ++pos) {
        out.push_back(bytes[pos]);
    }
    return true;
}
// rework bloom filter sizing
// inline coinbase split
