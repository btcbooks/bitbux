#include "harness.h"

#include <string.h>

#include <string>
#include <vector>

#include "core_data_stream.h"
#include "core_limits.h"
#include "core_serialize.h"
#include "core_uint256.h"

namespace {

const int32 INT32_LOWEST = -2147483647 - 1;
const int32 INT32_HIGHEST = 2147483647;
const int64 INT64_LOWEST = -9223372036854775807LL - 1;
const int64 INT64_HIGHEST = 9223372036854775807LL;

// Bytes of the unread part of a stream as small hex digits.
std::string StreamHex(const CDataStream& s) {
    const char digits[] = "0123456789abcdef";
    ByteVec bytes = s.ToVector();
    std::string hex;
    for (size_t i = 0; i < bytes.size(); ++i) {
        hex += digits[bytes[i] >> 4];
        hex += digits[bytes[i] & 0x0f];
    }
    return hex;
}

std::string CompactHex(uint64 n) {
    CDataStream s;
    WriteCompactSize(s, n);
    return StreamHex(s);
}

// Decodes a count prefix from raw bytes; reports whether the stream stayed
// good and how many bytes were left.
uint64 DecodeRaw(const unsigned char* bytes, size_t len, bool* good, size_t* left) {
    CDataStream s(bytes, len);
    uint64 n = ReadCompactSize(s);
    *good = s.Good();
    *left = s.Size();
    return n;
}

} // namespace

BB_TEST(core_data_stream_empty) {
    CDataStream s;
    BB_CHECK(s.Size() == 0);
    BB_CHECK(s.Empty());
    BB_CHECK(s.Good());
    BB_CHECK(s.Data() != NULL);
    BB_CHECK(s.ToVector().empty());
    BB_CHECK(s.ToString().empty());
    // Reading or skipping nothing from nothing is fine.
    BB_CHECK(s.Read(NULL, 0));
    BB_CHECK(s.Skip(0));
    BB_CHECK(s.Good());

    CDataStream fromNull(NULL, 0);
    BB_CHECK(fromNull.Empty());
    BB_CHECK(fromNull.Good());
    CDataStream fromEmpty((ByteVec()));
    BB_CHECK(fromEmpty.Empty());
}

BB_TEST(core_data_stream_write_then_read) {
    CDataStream s;
    s.Write("abcdef", 6);
    BB_CHECK(s.Size() == 6);
    BB_CHECK(!s.Empty());
    BB_CHECK(s.Data()[0] == 'a');
    BB_CHECK_EQUAL_STR(s.ToString(), "abcdef");

    char out[4];
    memset(out, 0, sizeof(out));
    BB_CHECK(s.Read(out, 2));
    BB_CHECK(out[0] == 'a' && out[1] == 'b');
    BB_CHECK(s.Size() == 4);
    BB_CHECK(s.Data()[0] == 'c');
    // Only what is not yet consumed is copied out.
    BB_CHECK_EQUAL_STR(s.ToString(), "cdef");
    BB_CHECK(s.ToVector().size() == 4);

    // Writing after a partial read appends behind the unread bytes.
    s.Write("gh", 2);
    BB_CHECK_EQUAL_STR(s.ToString(), "cdefgh");
    s.Write(NULL, 0);
    s.Write("ignored", 0);
    BB_CHECK(s.Size() == 6);

    BB_CHECK(s.Skip(5));
    BB_CHECK_EQUAL_STR(s.ToString(), "h");
    BB_CHECK(s.Read(out, 1));
    BB_CHECK(out[0] == 'h');
    BB_CHECK(s.Empty());
    BB_CHECK(s.Good());
}

BB_TEST(core_data_stream_underflow) {
    const unsigned char three[] = { 1, 2, 3 };
    CDataStream s(three, sizeof(three));
    unsigned char out[4];
    memset(out, 0xee, sizeof(out));

    // One byte too many: nothing is consumed, the destination is zeroed.
    BB_CHECK(!s.Read(out, 4));
    BB_CHECK(!s.Good());
    BB_CHECK(out[0] == 0 && out[1] == 0 && out[2] == 0 && out[3] == 0);
    BB_CHECK(s.Size() == 3);

    // The failure sticks: a read that would fit now fails as well.
    memset(out, 0xee, sizeof(out));
    BB_CHECK(!s.Read(out, 1));
    BB_CHECK(out[0] == 0);
    BB_CHECK(out[1] == 0xee);
    BB_CHECK(!s.Skip(1));
    BB_CHECK(!s.Good());

    s.Clear();
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    s.Write(three, sizeof(three));
    BB_CHECK(s.Read(out, 3));
    BB_CHECK(out[2] == 3);
    BB_CHECK(s.Good());
    // Exactly at the end: the next byte is missing.
    BB_CHECK(!s.Read(out, 1));
    BB_CHECK(!s.Good());
}

BB_TEST(core_data_stream_skip_and_fail_mark) {
    const unsigned char five[] = { 1, 2, 3, 4, 5 };
    CDataStream s(five, sizeof(five));
    BB_CHECK(s.Skip(5));
    BB_CHECK(s.Empty());
    BB_CHECK(s.Good());
    BB_CHECK(!s.Skip(1));
    BB_CHECK(!s.Good());

    CDataStream t(five, sizeof(five));
    BB_CHECK(!t.Skip(6));
    BB_CHECK(!t.Good());
    BB_CHECK(t.Size() == 5);

    CDataStream u(five, sizeof(five));
    BB_CHECK(u.Good());
    u.SetFail();
    BB_CHECK(!u.Good());
    unsigned char byte = 0x77;
    BB_CHECK(!u.Read(&byte, 1));
    BB_CHECK(byte == 0);
}

BB_TEST(core_data_stream_compact) {
    ByteVec bytes;
    for (int i = 0; i < 100; ++i) {
        bytes.push_back((unsigned char)i);
    }
    CDataStream s(bytes);
    BB_CHECK(s.Size() == 100);
    BB_CHECK(s.Skip(60));
    s.Compact();
    BB_CHECK(s.Size() == 40);
    BB_CHECK(s.Data()[0] == 60);
    BB_CHECK(s.ToVector()[39] == 99);
    // Nothing consumed: nothing changes.
    s.Compact();
    BB_CHECK(s.Size() == 40);
    BB_CHECK(s.Skip(40));
    s.Compact();
    BB_CHECK(s.Empty());
    s.Write("z", 1);
    BB_CHECK_EQUAL_STR(s.ToString(), "z");
    BB_CHECK(s.Good());
}

BB_TEST(core_data_stream_integer_layout) {
    CDataStream s;
    s << (uint8)0xab;
    BB_CHECK_EQUAL_STR(StreamHex(s), "ab");
    s.Clear();
    s << (uint16)0x0102;
    BB_CHECK_EQUAL_STR(StreamHex(s), "0201");
    s.Clear();
    s << (uint32)0x01020304;
    BB_CHECK_EQUAL_STR(StreamHex(s), "04030201");
    s.Clear();
    s << (uint64)0x0102030405060708ULL;
    BB_CHECK_EQUAL_STR(StreamHex(s), "0807060504030201");
    s.Clear();
    s << (int32)-2;
    BB_CHECK_EQUAL_STR(StreamHex(s), "feffffff");
    s.Clear();
    s << (int64)-2;
    BB_CHECK_EQUAL_STR(StreamHex(s), "feffffffffffffff");
    s.Clear();
    s << true << false;
    BB_CHECK_EQUAL_STR(StreamHex(s), "0100");
    s.Clear();
    // long is always eight bytes on the wire, with its sign extended.
    s << (long)-1;
    BB_CHECK_EQUAL_STR(StreamHex(s), "ffffffffffffffff");
    s.Clear();
    s << (unsigned long)0x1234;
    BB_CHECK_EQUAL_STR(StreamHex(s), "3412000000000000");
}

BB_TEST(core_data_stream_integer_roundtrip) {
    CDataStream s;
    s << (uint8)0 << (uint8)0xff;
    s << (uint16)0 << (uint16)0x1234 << (uint16)0xffff;
    s << (uint32)0 << (uint32)0x89abcdef << (uint32)0xffffffff;
    s << (uint64)0 << (uint64)0x0123456789abcdefULL << (uint64)0xffffffffffffffffULL;
    s << INT32_LOWEST << (int32)-1 << (int32)0 << INT32_HIGHEST;
    s << INT64_LOWEST << (int64)-1 << (int64)0 << INT64_HIGHEST;
    s << true << false;
    s << (long)-123456 << (unsigned long)123456;
    BB_CHECK(s.Size() == 2 * 1 + 3 * 2 + 3 * 4 + 3 * 8 + 4 * 4 + 4 * 8 + 2 * 1 + 2 * 8);

    uint8 a8 = 1;
    uint8 b8 = 1;
    s >> a8 >> b8;
    BB_CHECK(a8 == 0 && b8 == 0xff);

    uint16 a16 = 1;
    uint16 b16 = 1;
    uint16 c16 = 1;
    s >> a16 >> b16 >> c16;
    BB_CHECK(a16 == 0 && b16 == 0x1234 && c16 == 0xffff);

    uint32 a32 = 1;
    uint32 b32 = 1;
    uint32 c32 = 1;
    s >> a32 >> b32 >> c32;
    BB_CHECK(a32 == 0 && b32 == 0x89abcdef && c32 == 0xffffffff);

    uint64 a64 = 1;
    uint64 b64 = 1;
    uint64 c64 = 1;
    s >> a64 >> b64 >> c64;
    BB_CHECK(a64 == 0 && b64 == 0x0123456789abcdefULL && c64 == 0xffffffffffffffffULL);

    int32 i1 = 5;
    int32 i2 = 5;
    int32 i3 = 5;
    int32 i4 = 5;
    s >> i1 >> i2 >> i3 >> i4;
    BB_CHECK(i1 == INT32_LOWEST && i2 == -1 && i3 == 0 && i4 == INT32_HIGHEST);

    int64 l1 = 5;
    int64 l2 = 5;
    int64 l3 = 5;
    int64 l4 = 5;
    s >> l1 >> l2 >> l3 >> l4;
    BB_CHECK(l1 == INT64_LOWEST && l2 == -1 && l3 == 0 && l4 == INT64_HIGHEST);

    bool yes = false;
    bool no = true;
    s >> yes >> no;
    BB_CHECK(yes && !no);

    long sl = 0;
    unsigned long ul = 0;
    s >> sl >> ul;
    BB_CHECK(sl == -123456 && ul == 123456);

    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
}

BB_TEST(core_data_stream_integer_underflow) {
    // One byte short for each width: the value reads as zero and the
    // stream is marked.
    const unsigned char seven[] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff };

    CDataStream s16(seven, 1);
    uint16 v16 = 9;
    s16 >> v16;
    BB_CHECK(v16 == 0 && !s16.Good());

    CDataStream s32(seven, 3);
    uint32 v32 = 9;
    s32 >> v32;
    BB_CHECK(v32 == 0 && !s32.Good());

    CDataStream s64(seven, 7);
    uint64 v64 = 9;
    s64 >> v64;
    BB_CHECK(v64 == 0 && !s64.Good());

    CDataStream si(seven, 3);
    int32 vi = 9;
    si >> vi;
    BB_CHECK(vi == 0 && !si.Good());

    CDataStream sl(seven, 7);
    int64 vl = 9;
    sl >> vl;
    BB_CHECK(vl == 0 && !sl.Good());

    CDataStream s8;
    uint8 v8 = 9;
    s8 >> v8;
    BB_CHECK(v8 == 0 && !s8.Good());

    CDataStream sb;
    bool vb = true;
    sb >> vb;
    BB_CHECK(!vb && !sb.Good());

    // A good value followed by a missing one: the first is kept.
    CDataStream two(seven, 5);
    uint32 first = 0;
    uint32 second = 9;
    two >> first >> second;
    BB_CHECK(first == 0xffffffff);
    BB_CHECK(second == 0);
    BB_CHECK(!two.Good());
}

BB_TEST(core_data_stream_hash_values) {
    uint256 big = Uint256FromHex(
        "00112233445566778899aabbccddeeff0123456789abcdef0f1e2d3c4b5a6978");
    uint160 small = Uint160FromHex("00112233445566778899aabbccddeeff01234567");
    CDataStream s;
    s << big << small;
    BB_CHECK(s.Size() == 52);
    // Stored bytes go out as they are: least significant byte first.
    BB_CHECK(s.Data()[0] == 0x78);
    BB_CHECK(s.Data()[31] == 0x00);
    BB_CHECK(s.Data()[32] == 0x67);

    uint256 bigBack;
    uint160 smallBack;
    s >> bigBack >> smallBack;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(bigBack == big);
    BB_CHECK(smallBack == small);

    // Truncated by one byte.
    CDataStream shortBig;
    shortBig.Write(big.begin(), 31);
    uint256 partial(5);
    shortBig >> partial;
    BB_CHECK(!shortBig.Good());
    BB_CHECK(partial.IsNull());

    CDataStream shortSmall;
    shortSmall.Write(small.begin(), 19);
    uint160 partialSmall = small;
    shortSmall >> partialSmall;
    BB_CHECK(!shortSmall.Good());
    BB_CHECK(partialSmall.IsNull());
}

BB_TEST(core_serialize_compact_size_forms) {
    BB_CHECK_EQUAL_STR(CompactHex(0), "00");
    BB_CHECK_EQUAL_STR(CompactHex(1), "01");
    BB_CHECK_EQUAL_STR(CompactHex(252), "fc");
    // The first value that needs the two-byte form.
    BB_CHECK_EQUAL_STR(CompactHex(253), "fdfd00");
    BB_CHECK_EQUAL_STR(CompactHex(255), "fdff00");
    BB_CHECK_EQUAL_STR(CompactHex(256), "fd0001");
    BB_CHECK_EQUAL_STR(CompactHex(0xffff), "fdffff");
    BB_CHECK_EQUAL_STR(CompactHex(0x10000), "fe00000100");
    BB_CHECK_EQUAL_STR(CompactHex(0xffffffffULL), "feffffffff");
    BB_CHECK_EQUAL_STR(CompactHex(0x100000000ULL), "ff0000000001000000");
    BB_CHECK_EQUAL_STR(CompactHex(0xffffffffffffffffULL), "ffffffffffffffffff");
}

BB_TEST(core_serialize_compact_size_length) {
    BB_CHECK(GetCompactSizeLength(0) == 1);
    BB_CHECK(GetCompactSizeLength(252) == 1);
    BB_CHECK(GetCompactSizeLength(253) == 3);
    BB_CHECK(GetCompactSizeLength(0xffff) == 3);
    BB_CHECK(GetCompactSizeLength(0x10000) == 5);
    BB_CHECK(GetCompactSizeLength(0xffffffffULL) == 5);
    BB_CHECK(GetCompactSizeLength(0x100000000ULL) == 9);
    BB_CHECK(GetCompactSizeLength(0xffffffffffffffffULL) == 9);

    // The announced length always matches what is written.
    const uint64 values[] = { 0, 252, 253, 0xffff, 0x10000, 0xffffffffULL, 0x100000000ULL };
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i) {
        CDataStream s;
        WriteCompactSize(s, values[i]);
        BB_CHECK(s.Size() == GetCompactSizeLength(values[i]));
    }
}

BB_TEST(core_serialize_compact_size_roundtrip) {
    const uint64 values[] = { 0, 1, 252, 253, 254, 255, 256, 0xfffe, 0xffff, 0x10000, 0x10001,
                              MAX_COMPACT_SIZE - 1, MAX_COMPACT_SIZE };
    CDataStream s;
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i) {
        WriteCompactSize(s, values[i]);
    }
    for (size_t i = 0; i < sizeof(values) / sizeof(values[0]); ++i) {
        BB_CHECK(ReadCompactSize(s) == values[i]);
        BB_CHECK(s.Good());
    }
    BB_CHECK(s.Empty());
}

BB_TEST(core_serialize_compact_size_limit) {
    // One above the limit is well formed but refused.
    CDataStream s;
    WriteCompactSize(s, (uint64)MAX_COMPACT_SIZE + 1);
    BB_CHECK(ReadCompactSize(s) == 0);
    BB_CHECK(!s.Good());

    CDataStream wide;
    WriteCompactSize(wide, 0x100000000ULL);
    BB_CHECK(ReadCompactSize(wide) == 0);
    BB_CHECK(!wide.Good());

    CDataStream widest;
    WriteCompactSize(widest, 0xffffffffffffffffULL);
    BB_CHECK(ReadCompactSize(widest) == 0);
    BB_CHECK(!widest.Good());
}

BB_TEST(core_serialize_compact_size_shortest_form_only) {
    bool good = true;
    size_t left = 0;

    // 252 fits one byte; the three-byte form of it is refused.
    const unsigned char padded16[] = { 0xfd, 0xfc, 0x00 };
    BB_CHECK(DecodeRaw(padded16, sizeof(padded16), &good, &left) == 0);
    BB_CHECK(!good);
    const unsigned char zero16[] = { 0xfd, 0x00, 0x00 };
    BB_CHECK(DecodeRaw(zero16, sizeof(zero16), &good, &left) == 0);
    BB_CHECK(!good);

    // 0xffff fits the three-byte form.
    const unsigned char padded32[] = { 0xfe, 0xff, 0xff, 0x00, 0x00 };
    BB_CHECK(DecodeRaw(padded32, sizeof(padded32), &good, &left) == 0);
    BB_CHECK(!good);

    // 0xffffffff and 1 fit shorter forms than nine bytes.
    const unsigned char padded64[] = { 0xff, 0xff, 0xff, 0xff, 0xff, 0x00, 0x00, 0x00, 0x00 };
    BB_CHECK(DecodeRaw(padded64, sizeof(padded64), &good, &left) == 0);
    BB_CHECK(!good);
    const unsigned char one64[] = { 0xff, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
    BB_CHECK(DecodeRaw(one64, sizeof(one64), &good, &left) == 0);
    BB_CHECK(!good);

    // The smallest values of each form are accepted.
    const unsigned char least16[] = { 0xfd, 0xfd, 0x00, 0xaa };
    BB_CHECK(DecodeRaw(least16, sizeof(least16), &good, &left) == 253);
    BB_CHECK(good);
    BB_CHECK(left == 1);
    const unsigned char least32[] = { 0xfe, 0x00, 0x00, 0x01, 0x00 };
    BB_CHECK(DecodeRaw(least32, sizeof(least32), &good, &left) == 0x10000);
    BB_CHECK(good);
    BB_CHECK(left == 0);
}

BB_TEST(core_serialize_compact_size_truncated) {
    bool good = true;
    size_t left = 0;

    BB_CHECK(DecodeRaw(NULL, 0, &good, &left) == 0);
    BB_CHECK(!good);

    const unsigned char short16[] = { 0xfd, 0xfd };
    BB_CHECK(DecodeRaw(short16, sizeof(short16), &good, &left) == 0);
    BB_CHECK(!good);
    const unsigned char marker16[] = { 0xfd };
    BB_CHECK(DecodeRaw(marker16, sizeof(marker16), &good, &left) == 0);
    BB_CHECK(!good);
    const unsigned char short32[] = { 0xfe, 0x00, 0x00, 0x01 };
    BB_CHECK(DecodeRaw(short32, sizeof(short32), &good, &left) == 0);
    BB_CHECK(!good);
    const unsigned char short64[] = { 0xff, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00 };
    BB_CHECK(DecodeRaw(short64, sizeof(short64), &good, &left) == 0);
    BB_CHECK(!good);

    // A stream that already failed yields zero without looking at the data.
    const unsigned char fine[] = { 0x05 };
    CDataStream failed(fine, sizeof(fine));
    failed.SetFail();
    BB_CHECK(ReadCompactSize(failed) == 0);
    BB_CHECK(!failed.Good());
}

BB_TEST(core_serialize_var_bytes) {
    CDataStream s;
    ByteVec empty;
    WriteVarBytes(s, empty);
    BB_CHECK_EQUAL_STR(StreamHex(s), "00");

    ByteVec small;
    small.push_back(0xde);
    small.push_back(0xad);
    WriteVarBytes(s, small);
    BB_CHECK_EQUAL_STR(StreamHex(s), "0002dead");

    // Long enough for the three-byte count.
    ByteVec large;
    for (int i = 0; i < 300; ++i) {
        large.push_back((unsigned char)(i & 0xff));
    }
    WriteVarBytes(s, large);
    BB_CHECK(s.Size() == 1 + 3 + 3 + 300);

    ByteVec out(7, 0x11);
    BB_CHECK(ReadVarBytes(s, out, 10));
    BB_CHECK(out.empty());
    BB_CHECK(ReadVarBytes(s, out, 2));
    BB_CHECK(out == small);
    BB_CHECK(ReadVarBytes(s, out, 300));
    BB_CHECK(out == large);
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
}

BB_TEST(core_serialize_var_bytes_limits) {
    ByteVec five(5, 0x42);
    ByteVec out;

    // One byte over the caller's limit.
    CDataStream tooLong;
    WriteVarBytes(tooLong, five);
    BB_CHECK(!ReadVarBytes(tooLong, out, 4));
    BB_CHECK(!tooLong.Good());
    BB_CHECK(out.empty());

    CDataStream exact;
    WriteVarBytes(exact, five);
    BB_CHECK(ReadVarBytes(exact, out, 5));
    BB_CHECK(out == five);

    // The count promises more than the stream holds.
    const unsigned char lying[] = { 0x05, 0x01, 0x02 };
    CDataStream truncated(lying, sizeof(lying));
    BB_CHECK(!ReadVarBytes(truncated, out, 100));
    BB_CHECK(!truncated.Good());
    BB_CHECK(out.empty());

    // A huge count must fail without setting memory aside for it.
    const unsigned char huge[] = { 0xfe, 0x00, 0x00, 0x00, 0x02, 0x01 };
    CDataStream greedy(huge, sizeof(huge));
    BB_CHECK(!ReadVarBytes(greedy, out, (size_t)MAX_COMPACT_SIZE));
    BB_CHECK(!greedy.Good());

    CDataStream nothing;
    BB_CHECK(!ReadVarBytes(nothing, out, 100));
    BB_CHECK(!nothing.Good());
}

BB_TEST(core_serialize_var_string) {
    CDataStream s;
    WriteVarString(s, "");
    WriteVarString(s, "bux");
    std::string withZero("a\0b", 3);
    WriteVarString(s, withZero);
    BB_CHECK_EQUAL_STR(StreamHex(s), "000362757803610062");

    std::string out = "previous";
    BB_CHECK(ReadVarString(s, out, 0));
    BB_CHECK(out.empty());
    // The limit is inclusive.
    BB_CHECK(ReadVarString(s, out, 3));
    BB_CHECK_EQUAL_STR(out, "bux");
    BB_CHECK(ReadVarString(s, out, 16));
    BB_CHECK(out == withZero);
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());

    CDataStream tooLong;
    WriteVarString(tooLong, "grains");
    BB_CHECK(!ReadVarString(tooLong, out, 5));
    BB_CHECK(!tooLong.Good());
    BB_CHECK(out.empty());

    const unsigned char lying[] = { 0x04, 'a', 'b', 'c' };
    CDataStream truncated(lying, sizeof(lying));
    BB_CHECK(!ReadVarString(truncated, out, 100));
    BB_CHECK(!truncated.Good());

    // An agent text of the largest accepted size passes, one more does not.
    std::string agent(MAX_AGENT_LENGTH, 'x');
    CDataStream atLimit;
    WriteVarString(atLimit, agent);
    BB_CHECK(ReadVarString(atLimit, out, MAX_AGENT_LENGTH));
    BB_CHECK(out == agent);
    CDataStream overLimit;
    WriteVarString(overLimit, agent + "x");
    BB_CHECK(!ReadVarString(overLimit, out, MAX_AGENT_LENGTH));
}

BB_TEST(core_serialize_hash_list) {
    std::vector<uint256> hashes;
    hashes.push_back(uint256(1));
    hashes.push_back(Uint256FromHex(std::string(64, 'f')));
    hashes.push_back(uint256());

    CDataStream s;
    WriteHashList(s, hashes);
    BB_CHECK(s.Size() == 1 + 3 * 32);
    BB_CHECK(s.Data()[0] == 3);

    std::vector<uint256> out;
    BB_CHECK(ReadHashList(s, out, 3));
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(out.size() == 3);
    if (out.size() == 3) {
        BB_CHECK(out[0] == hashes[0]);
        BB_CHECK(out[1] == hashes[1]);
        BB_CHECK(out[2] == hashes[2]);
    }

    CDataStream none;
    WriteHashList(none, std::vector<uint256>());
    BB_CHECK_EQUAL_STR(StreamHex(none), "00");
    BB_CHECK(ReadHashList(none, out, 0));
    BB_CHECK(out.empty());

    // More entries than the caller allows.
    CDataStream tooMany;
    WriteHashList(tooMany, hashes);
    BB_CHECK(!ReadHashList(tooMany, out, 2));
    BB_CHECK(!tooMany.Good());
    BB_CHECK(out.empty());

    // The last hash is one byte short.
    CDataStream whole;
    WriteHashList(whole, hashes);
    CDataStream cut(whole.Data(), whole.Size() - 1);
    BB_CHECK(!ReadHashList(cut, out, 3));
    BB_CHECK(!cut.Good());
    BB_CHECK(out.empty());
}

BB_TEST(core_limits_size_predicates) {
    BB_CHECK(BlockSizeAllowed(1));
    BB_CHECK(BlockSizeAllowed(MAX_BLOCK_SIZE));
    BB_CHECK(!BlockSizeAllowed((uint64)MAX_BLOCK_SIZE + 1));
    BB_CHECK(TxSizeAllowed(1));
    BB_CHECK(TxSizeAllowed(MAX_TX_SIZE));
    BB_CHECK(!TxSizeAllowed((uint64)MAX_TX_SIZE + 1));
    BB_CHECK(PayloadSizeAllowed(0));
    BB_CHECK(PayloadSizeAllowed(MAX_MESSAGE_PAYLOAD));
    BB_CHECK(!PayloadSizeAllowed((uint64)MAX_MESSAGE_PAYLOAD + 1));
    // Sizes beyond 32 bits must not wrap into the accepted range.
    BB_CHECK(!BlockSizeAllowed(0x100000001ULL));
    BB_CHECK(!TxSizeAllowed(0x100000001ULL));
    BB_CHECK(!PayloadSizeAllowed(0x100000001ULL));
    BB_CHECK(!PayloadSizeAllowed(0xffffffffffffffffULL));

    // The limits nest: a transaction fits a block, a block fits a message.
    BB_CHECK(MAX_TX_SIZE < MAX_BLOCK_SIZE);
    BB_CHECK(MAX_BLOCK_SIZE_GEN <= MAX_BLOCK_SIZE);
    BB_CHECK(MAX_BLOCK_SIZE < MAX_MESSAGE_PAYLOAD);
    BB_CHECK(MAX_MESSAGE_PAYLOAD <= MAX_COMPACT_SIZE);
}

BB_TEST(core_limits_identity) {
    BB_CHECK_EQUAL_STR(std::string(CLIENT_VERSION_STRING), "0.1.0");
    BB_CHECK_EQUAL_STR(std::string(USER_AGENT), "/bitbux:0.1.0/");
    BB_CHECK(std::string(USER_AGENT).size() <= MAX_AGENT_LENGTH);
    BB_CHECK(PROTOCOL_VERSION == 10100);
    BB_CHECK(MIN_PEER_PROTOCOL_VERSION <= PROTOCOL_VERSION);
}
// reorder bloom filter sizing during reindex
