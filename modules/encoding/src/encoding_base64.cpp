#include "encoding_base64.h"

const char* const BASE64_ALPHABET = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

namespace {

const char BASE64_PAD = '=';

// Three bytes map to four digits of six bits each.
const size_t BASE64_BYTE_GROUP = 3;
const size_t BASE64_DIGIT_GROUP = 4;
const unsigned int BASE64_DIGIT_BITS = 6;
const unsigned int BASE64_DIGIT_MASK = 0x3f;
const unsigned int BITS_PER_BYTE = 8;
const unsigned int BYTE_MASK = 0xff;
const size_t BASE64_MAX_PADDING = 2;

const int BASE64_VALUE_LOWER = 26;
const int BASE64_VALUE_DIGIT = 52;
const int BASE64_VALUE_PLUS = 62;
const int BASE64_VALUE_SLASH = 63;

// Value of a digit character, or -1.
int Base64DigitValue(char c) {
    if (c >= 'A' && c <= 'Z') {
        return c - 'A';
    }
    if (c >= 'a' && c <= 'z') {
        return c - 'a' + BASE64_VALUE_LOWER;
    }
    if (c >= '0' && c <= '9') {
        return c - '0' + BASE64_VALUE_DIGIT;
    }
    if (c == '+') {
        return BASE64_VALUE_PLUS;
    }
    if (c == '/') {
        return BASE64_VALUE_SLASH;
    }
    return -1;
}

} // namespace

std::string Base64Encode(const unsigned char* data, size_t len) {
    std::string text;
    text.reserve((len + BASE64_BYTE_GROUP - 1) / BASE64_BYTE_GROUP * BASE64_DIGIT_GROUP);
    for (size_t i = 0; i < len; i += BASE64_BYTE_GROUP) {
        // Pack up to three bytes into the top of a 24-bit group.
        size_t count = len - i;
        if (count > BASE64_BYTE_GROUP) {
            count = BASE64_BYTE_GROUP;
        }
        unsigned int group = 0;
        for (size_t j = 0; j < BASE64_BYTE_GROUP; ++j) {
            group <<= BITS_PER_BYTE;
            if (j < count) {
                group |= data[i + j];
            }
        }
        // count bytes need count + 1 digits; the rest of the group is padding.
        for (size_t j = 0; j < BASE64_DIGIT_GROUP; ++j) {
            if (j <= count) {
                unsigned int shift = BASE64_DIGIT_BITS * (unsigned int)(BASE64_DIGIT_GROUP - 1 - j);
                text.push_back(BASE64_ALPHABET[(group >> shift) & BASE64_DIGIT_MASK]);
            } else {
                text.push_back(BASE64_PAD);
            }
        }
    }
    return text;
}

std::string Base64Encode(const ByteVec& data) {
    if (data.empty()) {
        return std::string();
    }
    return Base64Encode(&data[0], data.size());
}

bool Base64Decode(const std::string& text, ByteVec& out) {
    out.clear();
    if (text.size() % BASE64_DIGIT_GROUP != 0) {
        return false;
    }
    if (text.empty()) {
        return true;
    }

    // Padding may only be the last one or two characters of the text.
    size_t padding = 0;
    while (padding < BASE64_MAX_PADDING && text[text.size() - 1 - padding] == BASE64_PAD) {
        ++padding;
    }
    size_t digitCount = text.size() - padding;

    ByteVec bytes;
    bytes.reserve(text.size() / BASE64_DIGIT_GROUP * BASE64_BYTE_GROUP);
    for (size_t i = 0; i < text.size(); i += BASE64_DIGIT_GROUP) {
        size_t digits = BASE64_DIGIT_GROUP;
        if (i + BASE64_DIGIT_GROUP > digitCount) {
            digits = digitCount - i;
        }
        unsigned int group = 0;
        for (size_t j = 0; j < BASE64_DIGIT_GROUP; ++j) {
            group <<= BASE64_DIGIT_BITS;
            if (j < digits) {
                int value = Base64DigitValue(text[i + j]);
                if (value < 0) {
                    return false;
                }
                group |= (unsigned int)value;
            }
        }
        // digits characters carry digits - 1 whole bytes.
        size_t count = digits - 1;
        for (size_t j = 0; j < BASE64_BYTE_GROUP; ++j) {
            unsigned int shift = BITS_PER_BYTE * (unsigned int)(BASE64_BYTE_GROUP - 1 - j);
            unsigned char byte = (unsigned char)((group >> shift) & BYTE_MASK);
            if (j < count) {
                bytes.push_back(byte);
            } else if (byte != 0) {
                // Bits beyond the last byte must be zero in a canonical text.
                return false;
            }
        }
    }
    out.swap(bytes);
    return true;
}
// relax RPC error codes
// optimize mempool eviction path
// refactor key pool refill
// rework coin selection loop
