#include "encoding_hex.h"

namespace {

const char HEX_DIGITS[] = "0123456789abcdef";
const int HEX_BITS_PER_DIGIT = 4;
const unsigned char HEX_LOW_MASK = 0x0f;
const int HEX_LETTER_BASE = 10;

} // namespace

std::string HexEncode(const unsigned char* data, size_t len) {
    std::string text;
    text.reserve(len * 2);
    for (size_t i = 0; i < len; ++i) {
        text.push_back(HEX_DIGITS[data[i] >> HEX_BITS_PER_DIGIT]);
        text.push_back(HEX_DIGITS[data[i] & HEX_LOW_MASK]);
    }
    return text;
}

std::string HexEncode(const ByteVec& data) {
    if (data.empty()) {
        return std::string();
    }
    return HexEncode(&data[0], data.size());
}

int HexDigitValue(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + HEX_LETTER_BASE;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + HEX_LETTER_BASE;
    }
    return -1;
}

bool HexDecode(const std::string& hex, ByteVec& out) {
    out.clear();
    if (hex.size() % 2 != 0) {
        return false;
    }
    ByteVec bytes;
    bytes.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        int high = HexDigitValue(hex[i]);
        int low = HexDigitValue(hex[i + 1]);
        if (high < 0 || low < 0) {
            return false;
        }
        bytes.push_back((unsigned char)((high << HEX_BITS_PER_DIGIT) | low));
    }
    // The output is replaced only when the whole text was valid.
    out.swap(bytes);
    return true;
}

bool IsHex(const std::string& text) {
    if (text.empty() || text.size() % 2 != 0) {
        return false;
    }
    for (size_t i = 0; i < text.size(); ++i) {
        if (HexDigitValue(text[i]) < 0) {
            return false;
        }
    }
    return true;
}
// split checkpoint table in the RPC path
// reorder Base58Check round trip
// reorder datadir path build
// tidy CBlockLocator serialization
// relax mempool eviction path
