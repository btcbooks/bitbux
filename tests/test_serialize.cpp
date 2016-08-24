#include "harness.h"

#include <string>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "core_limits.h"
#include "core_data_stream.h"
#include "core_serialize.h"
#include "core_block_locator.h"
#include "core_spv_node.h"
#include "encoding_hex.h"
#include "crypto_sha256d.h"
#include "crypto_hash160.h"
#include "script_opcodes.h"
#include "script_script.h"
#include "script_standard.h"
#include "tx_outpoint.h"
#include "tx_inout.h"
#include "tx_transaction.h"
#include "block_header.h"
#include "block_block.h"
#include "net_inv.h"
#include "net_address.h"
#include "db_tx_db.h"
#include "db_block_tree_db.h"

// Cross-module serialization checks: nested structures must survive a full
// round trip byte for byte, and every strict prefix of a wire form must be
// rejected through the failure mark of the stream.

namespace {

const unsigned int SAMPLE_TX_COUNT = 5;
const unsigned int LONG_PUSH_SIZE = 300;
const unsigned int SHORT_PUSH_SIZE = 20;
const uint32 SAMPLE_TIME = 1797470000;
const uint32 SAMPLE_BITS = 0x207fffff;
const uint32 SAMPLE_NONCE = 77;
const int64 SAMPLE_VALUE_STEP = 12345678;

// Hash of a small counter, used wherever a test needs distinct hashes.
uint256 CounterHash(unsigned int n) {
    unsigned char bytes[4];
    bytes[0] = (unsigned char)(n & 0xff);
    bytes[1] = (unsigned char)((n >> 8) & 0xff);
    bytes[2] = (unsigned char)((n >> 16) & 0xff);
    bytes[3] = (unsigned char)((n >> 24) & 0xff);
    return Hash256(bytes, sizeof(bytes));
}

ByteVec PatternBytes(unsigned int len, unsigned int seed) {
    ByteVec out;
    for (unsigned int i = 0; i < len; ++i) {
        out.push_back((unsigned char)((seed * 31 + i * 7) & 0xff));
    }
    return out;
}

// A transaction whose shape depends on the seed: the number of inputs and
// outputs varies, and one input script is long enough to need the three
// byte form of the count prefix.
CTransaction SampleTx(unsigned int seed) {
    CTransaction tx;
    tx.m_version = TX_CURRENT_VERSION;
    tx.m_lockTime = seed;
    unsigned int inputs = 1 + seed % 3;
    unsigned int outputs = 1 + (seed + 1) % 4;
    for (unsigned int i = 0; i < inputs; ++i) {
        CScript sig;
        unsigned int len = (i == 0 && seed % 2 == 0) ? LONG_PUSH_SIZE : SHORT_PUSH_SIZE;
        sig.PushData(PatternBytes(len, seed + i));
        tx.m_vin.push_back(CTxIn(COutPoint(CounterHash(seed * 100 + i), i), sig,
                                 SEQUENCE_FINAL - i));
    }
    for (unsigned int i = 0; i < outputs; ++i) {
        ByteVec idBytes = PatternBytes(SHORT_PUSH_SIZE, seed * 3 + i);
        uint160 keyId = Hash160(idBytes);
        tx.m_vout.push_back(CTxOut((int64)(i + 1) * SAMPLE_VALUE_STEP,
                                   MakePayToKeyHash(keyId)));
    }
    return tx;
}

CBlock SampleBlock() {
    CBlock block;
    block.m_header.m_version = BLOCK_CURRENT_VERSION;
    block.m_header.m_hashPrev = CounterHash(9001);
    block.m_header.m_time = SAMPLE_TIME;
    block.m_header.m_bits = SAMPLE_BITS;
    block.m_header.m_nonce = SAMPLE_NONCE;
    for (unsigned int i = 0; i < SAMPLE_TX_COUNT; ++i) {
        block.m_vtx.push_back(SampleTx(i));
    }
    block.m_header.m_merkleRoot = block.BuildMerkleRoot();
    return block;
}

std::string StreamHex(const CDataStream& s) {
    return HexEncode(s.ToVector());
}

// Feeds the given hex to ReadCompactSize and tells whether the stream
// stayed good; *value receives what was read.
bool ReadCompactHex(const std::string& hex, uint64* value) {
    ByteVec bytes;
    if (!HexDecode(hex, bytes)) {
        return false;
    }
    CDataStream s(bytes);
    *value = ReadCompactSize(s);
    return s.Good();
}

} // namespace

BB_TEST(top_serialize_block_round_trip_bytes) {
    CBlock block = SampleBlock();
    CDataStream out;
    out << block;
    ByteVec bytes = out.ToVector();
    BB_CHECK(bytes.size() > BLOCK_HEADER_SIZE);
    BB_CHECK(block.GetSerializeSize() == (unsigned int)bytes.size());

    CDataStream in(bytes);
    CBlock copy;
    in >> copy;
    BB_CHECK(in.Good());
    BB_CHECK(in.Empty());
    BB_CHECK(copy.m_vtx.size() == block.m_vtx.size());
    BB_CHECK(copy.GetHash() == block.GetHash());
    BB_CHECK(copy.BuildMerkleRoot() == block.m_header.m_merkleRoot);
    for (size_t i = 0; i < block.m_vtx.size() && i < copy.m_vtx.size(); ++i) {
        BB_CHECK(copy.m_vtx[i] == block.m_vtx[i]);
        BB_CHECK(copy.m_vtx[i].GetHash() == block.m_vtx[i].GetHash());
    }

    CDataStream again;
    again << copy;
    BB_CHECK_EQUAL_STR(StreamHex(again), HexEncode(bytes));
}

BB_TEST(top_serialize_block_every_prefix_fails) {
    CBlock block = SampleBlock();
    CDataStream out;
    out << block;
    ByteVec bytes = out.ToVector();
    BB_CHECK(!bytes.empty());

    // Any strict prefix lacks bytes the reader needs, so the stream must
    // end up failed for each of them.
    size_t rejected = 0;
    for (size_t len = 0; len < bytes.size(); ++len) {
        CDataStream in(&bytes[0], len);
        CBlock copy;
        in >> copy;
        if (!in.Good()) {
            ++rejected;
        }
    }
    BB_CHECK(rejected == bytes.size());
}

BB_TEST(top_serialize_tx_every_prefix_fails) {
    for (unsigned int seed = 0; seed < SAMPLE_TX_COUNT; ++seed) {
        CTransaction tx = SampleTx(seed);
        CDataStream out;
        out << tx;
        ByteVec bytes = out.ToVector();
        BB_CHECK(tx.GetSerializeSize() == (unsigned int)bytes.size());

        size_t rejected = 0;
        for (size_t len = 0; len < bytes.size(); ++len) {
            CDataStream in(&bytes[0], len);
            CTransaction copy;
            in >> copy;
            if (!in.Good()) {
                ++rejected;
            }
        }
        BB_CHECK(rejected == bytes.size());

        CDataStream whole(bytes);
        CTransaction copy;
        whole >> copy;
        BB_CHECK(whole.Good());
        BB_CHECK(whole.Empty());
        BB_CHECK(copy == tx);
    }
}

BB_TEST(top_serialize_block_tx_offsets) {
    CBlock block = SampleBlock();
    CDataStream out;
    out << block;
    ByteVec bytes = out.ToVector();

    // Five transactions need a one byte count right after the header.
    BB_CHECK(block.GetTxOffset(0) == (unsigned int)(BLOCK_HEADER_SIZE + 1));

    for (unsigned int i = 0; i < block.m_vtx.size(); ++i) {
        unsigned int offset = block.GetTxOffset(i);
        BB_CHECK(offset < bytes.size());
        if (offset >= bytes.size()) {
            continue;
        }
        CDataStream in(&bytes[offset], bytes.size() - offset);
        CTransaction tx;
        in >> tx;
        BB_CHECK(in.Good());
        BB_CHECK(tx == block.m_vtx[i]);
        if (i + 1 < block.m_vtx.size()) {
            BB_CHECK(block.GetTxOffset(i + 1) == offset + block.m_vtx[i].GetSerializeSize());
        } else {
            BB_CHECK(in.Empty());
        }
    }
}

BB_TEST(top_serialize_header_is_block_prefix) {
    CBlock block = SampleBlock();
    CDataStream blockStream;
    blockStream << block;
    ByteVec blockBytes = blockStream.ToVector();

    CDataStream headerStream;
    headerStream << block.m_header;
    ByteVec headerBytes = headerStream.ToVector();
    BB_CHECK(headerBytes.size() == BLOCK_HEADER_SIZE);
    BB_CHECK(blockBytes.size() > BLOCK_HEADER_SIZE);

    ByteVec prefix(blockBytes.begin(), blockBytes.begin() + BLOCK_HEADER_SIZE);
    BB_CHECK_EQUAL_STR(HexEncode(prefix), HexEncode(headerBytes));
    BB_CHECK(Hash256(headerBytes) == block.GetHash());
}

BB_TEST(top_serialize_fixed_width_layout) {
    CDataStream s;
    s << (uint8)0x12 << (uint16)0x3456 << (uint32)0x789abcde;
    s << (uint64)0x0102030405060708ULL;
    s << (int32)-1 << (int64)-2 << true << false;
    BB_CHECK_EQUAL_STR(StreamHex(s),
        "12" "5634" "debc9a78" "0807060504030201" "ffffffff" "feffffffffffffff" "01" "00");

    uint8 a = 0;
    uint16 b = 0;
    uint32 c = 0;
    uint64 d = 0;
    int32 e = 0;
    int64 f = 0;
    bool g = false;
    bool h = true;
    s >> a >> b >> c >> d >> e >> f >> g >> h;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(a == 0x12);
    BB_CHECK(b == 0x3456);
    BB_CHECK(c == 0x789abcde);
    BB_CHECK(d == 0x0102030405060708ULL);
    BB_CHECK(e == -1);
    BB_CHECK(f == -2);
    BB_CHECK(g);
    BB_CHECK(!h);

    // One more read runs past the end and must only mark the stream.
    uint32 extra = 5;
    s >> extra;
    BB_CHECK(!s.Good());
    BB_CHECK(extra == 0);
}

BB_TEST(top_serialize_compact_size_boundaries) {
    struct CCase {
        uint64 m_value;
        const char* m_hex;
    };
    const CCase cases[] = {
        { 0, "00" },
        { 1, "01" },
        { 252, "fc" },
        { 253, "fdfd00" },
        { 254, "fdfe00" },
        { 65535, "fdffff" },
        { 65536, "fe00000100" },
        { MAX_COMPACT_SIZE, "fe00000002" }
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        CDataStream s;
        WriteCompactSize(s, cases[i].m_value);
        BB_CHECK_EQUAL_STR(StreamHex(s), cases[i].m_hex);
        BB_CHECK(GetCompactSizeLength(cases[i].m_value) == (unsigned int)s.Size());
        uint64 back = ReadCompactSize(s);
        BB_CHECK(s.Good());
        BB_CHECK(s.Empty());
        BB_CHECK(back == cases[i].m_value);
    }
}

BB_TEST(top_serialize_compact_size_rejects_bad_forms) {
    uint64 value = 0;
    // Longer forms than needed.
    BB_CHECK(!ReadCompactHex("fd0000", &value));
    BB_CHECK(!ReadCompactHex("fdfc00", &value));
    BB_CHECK(!ReadCompactHex("feffff0000", &value));
    BB_CHECK(!ReadCompactHex("ff0000000100000000", &value));
    BB_CHECK(!ReadCompactHex("ffffffffff00000000", &value));
    // One above the limit, in the shortest form.
    BB_CHECK(!ReadCompactHex("fe01000002", &value));
    BB_CHECK(!ReadCompactHex("ff0000000001000000", &value));
    // Cut short.
    BB_CHECK(!ReadCompactHex("fd", &value));
    BB_CHECK(!ReadCompactHex("fdfd", &value));
    BB_CHECK(!ReadCompactHex("fe000001", &value));
    // The largest accepted value still reads.
    BB_CHECK(ReadCompactHex("fe00000002", &value));
    BB_CHECK(value == MAX_COMPACT_SIZE);
}

BB_TEST(top_serialize_var_bytes_and_strings) {
    const size_t limit = 1000;
    ByteVec data = PatternBytes(LONG_PUSH_SIZE, 3);
    std::string text = "postage for a letter";

    CDataStream s;
    WriteVarBytes(s, data);
    WriteVarString(s, text);
    WriteVarBytes(s, ByteVec());
    WriteVarString(s, std::string());
    // 300 bytes take a three byte prefix, the text a one byte prefix.
    BB_CHECK(s.Size() == 3 + data.size() + 1 + text.size() + 1 + 1);

    ByteVec dataBack;
    std::string textBack;
    ByteVec emptyBytes(1, 0x55);
    std::string emptyText = "x";
    BB_CHECK(ReadVarBytes(s, dataBack, limit));
    BB_CHECK(ReadVarString(s, textBack, limit));
    BB_CHECK(ReadVarBytes(s, emptyBytes, limit));
    BB_CHECK(ReadVarString(s, emptyText, limit));
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(dataBack == data);
    BB_CHECK_EQUAL_STR(textBack, text);
    BB_CHECK(emptyBytes.empty());
    BB_CHECK(emptyText.empty());

    // A length one above the caller's limit is refused, the limit itself
    // is accepted.
    CDataStream tight;
    WriteVarBytes(tight, data);
    ByteVec refused;
    BB_CHECK(!ReadVarBytes(tight, refused, data.size() - 1));

    CDataStream exact;
    WriteVarBytes(exact, data);
    ByteVec accepted;
    BB_CHECK(ReadVarBytes(exact, accepted, data.size()));
    BB_CHECK(accepted == data);

    // A prefix that promises more bytes than the stream holds.
    CDataStream lying;
    WriteCompactSize(lying, (uint64)10);
    lying << (uint8)1;
    ByteVec none;
    BB_CHECK(!ReadVarBytes(lying, none, limit));
}

BB_TEST(top_serialize_hash_list_and_locator) {
    std::vector<uint256> hashes;
    for (unsigned int i = 0; i < MAX_LOCATOR_ENTRIES; ++i) {
        hashes.push_back(CounterHash(i));
    }

    CDataStream s;
    WriteHashList(s, hashes);
    BB_CHECK(s.Size() == 1 + hashes.size() * uint256::WIDTH);
    ByteVec wire = s.ToVector();

    std::vector<uint256> back;
    BB_CHECK(ReadHashList(s, back, hashes.size()));
    BB_CHECK(s.Empty());
    BB_CHECK(back == hashes);

    CDataStream tight(wire);
    std::vector<uint256> refused;
    BB_CHECK(!ReadHashList(tight, refused, hashes.size() - 1));

    // The locator uses the same wire form and accepts exactly the maximum
    // number of entries.
    CBlockLocator locator;
    locator.m_have = hashes;
    CDataStream ls;
    ls << locator;
    BB_CHECK_EQUAL_STR(StreamHex(ls), HexEncode(wire));
    CBlockLocator locatorBack;
    ls >> locatorBack;
    BB_CHECK(ls.Good());
    BB_CHECK(locatorBack.m_have == hashes);

    locator.m_have.push_back(CounterHash(MAX_LOCATOR_ENTRIES));
    CDataStream over;
    over << locator;
    CBlockLocator overBack;
    over >> overBack;
    BB_CHECK(!over.Good());
}

BB_TEST(top_serialize_small_records_round_trip) {
    // Inventory entry: 4-byte type then the hash in digest order.
    uint256 hash = CounterHash(7);
    CInv inv(INV_BLOCK, hash);
    CDataStream invStream;
    invStream << inv;
    BB_CHECK_EQUAL_STR(StreamHex(invStream),
                       std::string("02000000") + HexEncode(hash.begin(), hash.size()));
    CInv invBack;
    invStream >> invBack;
    BB_CHECK(invStream.Good());
    BB_CHECK(invBack == inv);

    // Peer address: time, services, four address bytes, port in network
    // order.
    const unsigned char ip[NET_IPV4_SIZE] = { 10, 20, 30, 40 };
    const uint16 port = 0x1e85;
    const uint32 seen = 0x01020304;
    CAddress addr(CService(ip, port), NODE_LEDGER, seen);
    CDataStream addrStream;
    addrStream << addr;
    BB_CHECK_EQUAL_STR(StreamHex(addrStream), "04030201" "0100000000000000" "0a141e28" "1e85");
    CAddress addrBack;
    addrStream >> addrBack;
    BB_CHECK(addrStream.Good());
    BB_CHECK(addrStream.Empty());
    BB_CHECK(addrBack.m_service == addr.m_service);
    BB_CHECK(addrBack.m_services == addr.m_services);
    BB_CHECK(addrBack.m_time == addr.m_time);

    // Outpoint: hash then index.
    COutPoint outpoint(hash, 0x01020304);
    CDataStream opStream;
    opStream << outpoint;
    BB_CHECK_EQUAL_STR(StreamHex(opStream),
                       HexEncode(hash.begin(), hash.size()) + "04030201");
    COutPoint opBack;
    opStream >> opBack;
    BB_CHECK(opStream.Good());
    BB_CHECK(opBack == outpoint);
}

BB_TEST(top_serialize_index_records_round_trip) {
    const unsigned int outputs = 3;
    CTxIndex index(CDiskTxPos(1, 1000, 81), 42, outputs);
    BB_CHECK(index.m_spent.size() == outputs);
    index.m_spent[1] = CDiskTxPos(2, 5000, 300);

    CDataStream s;
    s << index;
    ByteVec bytes = s.ToVector();
    CTxIndex back;
    s >> back;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(back.m_pos == index.m_pos);
    BB_CHECK(back.m_height == index.m_height);
    BB_CHECK(back.m_spent.size() == outputs);
    if (back.m_spent.size() == outputs) {
        BB_CHECK(back.m_spent[0].IsNull());
        BB_CHECK(back.m_spent[1] == index.m_spent[1]);
        BB_CHECK(back.m_spent[2].IsNull());
    }
    CDataStream again;
    again << back;
    BB_CHECK_EQUAL_STR(StreamHex(again), HexEncode(bytes));

    size_t rejected = 0;
    for (size_t len = 0; len < bytes.size(); ++len) {
        CDataStream in(&bytes[0], len);
        CTxIndex cut;
        in >> cut;
        if (!in.Good()) {
            ++rejected;
        }
    }
    BB_CHECK(rejected == bytes.size());

    CDiskBlockIndex disk;
    disk.m_hashPrev = CounterHash(1);
    disk.m_height = 12;
    disk.m_file = 1;
    disk.m_blockPos = 4096;
    disk.m_version = BLOCK_CURRENT_VERSION;
    disk.m_merkleRoot = CounterHash(2);
    disk.m_time = SAMPLE_TIME;
    disk.m_bits = SAMPLE_BITS;
    disk.m_nonce = SAMPLE_NONCE;
    CDataStream ds;
    ds << disk;
    ByteVec diskBytes = ds.ToVector();
    CDiskBlockIndex diskBack;
    ds >> diskBack;
    BB_CHECK(ds.Good());
    BB_CHECK(ds.Empty());
    BB_CHECK(diskBack.m_hashPrev == disk.m_hashPrev);
    BB_CHECK(diskBack.m_height == disk.m_height);
    BB_CHECK(diskBack.m_file == disk.m_file);
    BB_CHECK(diskBack.m_blockPos == disk.m_blockPos);
    BB_CHECK(diskBack.m_version == disk.m_version);
    BB_CHECK(diskBack.m_merkleRoot == disk.m_merkleRoot);
    BB_CHECK(diskBack.m_time == disk.m_time);
    BB_CHECK(diskBack.m_bits == disk.m_bits);
    BB_CHECK(diskBack.m_nonce == disk.m_nonce);
    CDataStream diskAgain;
    diskAgain << diskBack;
    BB_CHECK_EQUAL_STR(StreamHex(diskAgain), HexEncode(diskBytes));
}

BB_TEST(top_serialize_spv_node_round_trip) {
    CBlock block = SampleBlock();
    CSpvNode node;
    node.m_hash = block.GetHash();
    node.m_hashPrev = block.m_header.m_hashPrev;
    node.m_merkleRoot = block.m_header.m_merkleRoot;
    node.m_height = 3;
    node.m_time = block.m_header.m_time;
    node.m_bits = block.m_header.m_bits;

    CDataStream s;
    s << node;
    ByteVec bytes = s.ToVector();
    CSpvNode back;
    s >> back;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(back.m_hash == node.m_hash);
    BB_CHECK(back.m_hashPrev == node.m_hashPrev);
    BB_CHECK(back.m_merkleRoot == node.m_merkleRoot);
    BB_CHECK(back.m_height == node.m_height);
    BB_CHECK(back.m_time == node.m_time);
    BB_CHECK(back.m_bits == node.m_bits);

    size_t rejected = 0;
    for (size_t len = 0; len < bytes.size(); ++len) {
        CDataStream in(&bytes[0], len);
        CSpvNode cut;
        in >> cut;
        if (!in.Good()) {
            ++rejected;
        }
    }
    BB_CHECK(rejected == bytes.size());
}

BB_TEST(top_serialize_script_size_limit) {
    // A script of exactly the maximum size reads back; one byte more fails
    // the stream.
    ByteVec body(MAX_SCRIPT_SIZE, (unsigned char)OP_NOP);
    CScript atLimit(body);
    CDataStream ok;
    ok << atLimit;
    CScript back;
    ok >> back;
    BB_CHECK(ok.Good());
    BB_CHECK(back == atLimit);

    body.push_back((unsigned char)OP_NOP);
    CScript overLimit(body);
    CDataStream bad;
    bad << overLimit;
    CScript refused;
    bad >> refused;
    BB_CHECK(!bad.Good());
}

BB_TEST(top_serialize_stream_compact_keeps_content) {
    CDataStream s;
    for (uint32 i = 0; i < 100; ++i) {
        s << i;
    }
    uint32 value = 0;
    for (uint32 i = 0; i < 40; ++i) {
        s >> value;
        BB_CHECK(value == i);
    }
    size_t before = s.Size();
    s.Compact();
    BB_CHECK(s.Size() == before);
    for (uint32 i = 40; i < 100; ++i) {
        s >> value;
        BB_CHECK(value == i);
    }
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
}
// relax headers sync window
// trim RPC error codes on 32-bit builds
