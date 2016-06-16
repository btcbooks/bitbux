#include "harness.h"

#include "core_limits.h"
#include "core_types.h"
#include "encoding_hex.h"
#include "script_script.h"
#include "block_block.h"
#include "miner_coinbase.h"
#include "miner_template.h"

namespace {

const int64 TEST_VALUE = 4000000000LL;

std::string ScriptHex(int height, unsigned int extraNonce)
{
    return HexEncode(BuildCoinbaseScript(height, extraNonce).Bytes());
}

CScript TestPayTo()
{
    ByteVec tag;
    tag.push_back(0x42);
    CScript script;
    script.PushData(tag);
    return script;
}

bool RoundTrips(int height, unsigned int extraNonce)
{
    int gotHeight = -1;
    unsigned int gotNonce = 1;
    if (!ParseCoinbaseScript(BuildCoinbaseScript(height, extraNonce), &gotHeight, &gotNonce)) {
        return false;
    }
    return gotHeight == height && gotNonce == extraNonce;
}

}

BB_TEST(miner_coinbase_script_small_heights)
{
    // Zero is the empty-push constant and 1 to 16 are single opcodes.
    BB_CHECK_EQUAL_STR(ScriptHex(0, 0), "0000");
    BB_CHECK_EQUAL_STR(ScriptHex(1, 0), "5000");
    BB_CHECK_EQUAL_STR(ScriptHex(16, 0), "5f00");
    BB_CHECK_EQUAL_STR(ScriptHex(0, 1), "0050");
    BB_CHECK_EQUAL_STR(ScriptHex(0, 16), "005f");
}

BB_TEST(miner_coinbase_script_pushed_heights)
{
    // From 17 on the number is a data push; 128 and 65535 need an extra
    // byte because the top bit of the last byte is the sign.
    BB_CHECK_EQUAL_STR(ScriptHex(17, 0), "011100");
    BB_CHECK_EQUAL_STR(ScriptHex(127, 0), "017f00");
    BB_CHECK_EQUAL_STR(ScriptHex(128, 0), "02800000");
    BB_CHECK_EQUAL_STR(ScriptHex(65535, 0), "03ffff0000");
    BB_CHECK_EQUAL_STR(ScriptHex(17, 17), "01110111");
    BB_CHECK_EQUAL_STR(ScriptHex(1, 0xffffffff), "5005ffffffff00");
}

BB_TEST(miner_coinbase_script_roundtrip_boundaries)
{
    static const int HEIGHTS[] = { 0, 1, 16, 17, 127, 128, 255, 256, 32767, 32768, 65535,
                                   65536, 8388607, 8388608, COINBASE_HEIGHT_MAX };
    static const unsigned int NONCES[] = { 0, 1, 16, 17, 127, 128, 65535, 0x7fffffff,
                                           0x80000000, COINBASE_EXTRA_NONCE_MAX };
    for (size_t i = 0; i < sizeof(HEIGHTS) / sizeof(HEIGHTS[0]); ++i) {
        for (size_t j = 0; j < sizeof(NONCES) / sizeof(NONCES[0]); ++j) {
            BB_CHECK(RoundTrips(HEIGHTS[i], NONCES[j]));
        }
    }
}

BB_TEST(miner_coinbase_script_rejects_other_shapes)
{
    int height = 0;
    unsigned int nonce = 0;

    BB_CHECK(!ParseCoinbaseScript(CScript(), &height, &nonce));

    // One number only.
    CScript single;
    single.PushInt(5);
    BB_CHECK(!ParseCoinbaseScript(single, &height, &nonce));

    // Three numbers.
    CScript triple;
    triple.PushInt(5).PushInt(6).PushInt(7);
    BB_CHECK(!ParseCoinbaseScript(triple, &height, &nonce));

    // Negative numbers.
    CScript negativeHeight;
    negativeHeight.PushInt(-1).PushInt(0);
    BB_CHECK(!ParseCoinbaseScript(negativeHeight, &height, &nonce));
    CScript negativeNonce;
    negativeNonce.PushInt(100).PushInt(-200);
    BB_CHECK(!ParseCoinbaseScript(negativeNonce, &height, &nonce));

    // Height above the range of int.
    CScript hugeHeight;
    hugeHeight.PushInt((int64)COINBASE_HEIGHT_MAX + 1).PushInt(0);
    BB_CHECK(!ParseCoinbaseScript(hugeHeight, &height, &nonce));

    // Extra nonce above 32 bits.
    CScript hugeNonce;
    hugeNonce.PushInt(1).PushInt((int64)COINBASE_EXTRA_NONCE_MAX + 1);
    BB_CHECK(!ParseCoinbaseScript(hugeNonce, &height, &nonce));

    // The value 5 pushed as data instead of the constant opcode.
    ByteVec five;
    five.push_back(0x05);
    CScript longForm;
    longForm.PushData(five).PushInt(0);
    BB_CHECK(!ParseCoinbaseScript(longForm, &height, &nonce));

    // A truncated push.
    ByteVec raw;
    raw.push_back(0x02);
    raw.push_back(0x11);
    BB_CHECK(!ParseCoinbaseScript(CScript(raw), &height, &nonce));
}

BB_TEST(miner_coinbase_create_shape)
{
    CScript payTo = TestPayTo();
    CTransaction tx = CreateCoinbase(128, 7, TEST_VALUE, payTo);
    BB_CHECK(tx.IsCoinBase());
    BB_CHECK(tx.m_vin.size() == 1);
    BB_CHECK(tx.m_vin[0].m_prevout.IsNull());
    BB_CHECK(tx.m_vin[0].m_sequence == SEQUENCE_FINAL);
    BB_CHECK(tx.m_vin[0].m_scriptSig == BuildCoinbaseScript(128, 7));
    BB_CHECK(tx.m_vout.size() == 1);
    BB_CHECK(tx.m_vout[0].m_value == TEST_VALUE);
    BB_CHECK(tx.m_vout[0].m_scriptPubKey == payTo);
    BB_CHECK(tx.m_lockTime == 0);

    unsigned int nonce = 0;
    BB_CHECK(GetCoinbaseExtraNonce(tx, &nonce));
    BB_CHECK(nonce == 7);
    int height = 0;
    BB_CHECK(GetCoinbaseHeight(tx, &height));
    BB_CHECK(height == 128);

    // Different heights give different transactions.
    CTransaction other = CreateCoinbase(129, 7, TEST_VALUE, payTo);
    BB_CHECK(other.GetHash() != tx.GetHash());
}

BB_TEST(miner_coinbase_extra_nonce_of_non_coinbase)
{
    CTransaction tx = CreateCoinbase(3, 0, TEST_VALUE, TestPayTo());
    tx.m_vin[0].m_prevout.m_n = 0;
    unsigned int nonce = 0;
    BB_CHECK(!GetCoinbaseExtraNonce(tx, &nonce));
    int height = 0;
    BB_CHECK(!GetCoinbaseHeight(tx, &height));
}

BB_TEST(miner_coinbase_bump_extra_nonce)
{
    CBlock block;
    block.m_vtx.push_back(CreateCoinbase(200, 16, TEST_VALUE, TestPayTo()));
    block.m_header.m_merkleRoot = block.BuildMerkleRoot();
    uint256 rootBefore = block.m_header.m_merkleRoot;

    // 16 -> 17 crosses from the constant opcode form to the push form.
    BB_CHECK(BumpExtraNonce(block));
    unsigned int nonce = 0;
    BB_CHECK(GetCoinbaseExtraNonce(block.m_vtx[0], &nonce));
    BB_CHECK(nonce == 17);
    int height = 0;
    BB_CHECK(GetCoinbaseHeight(block.m_vtx[0], &height));
    BB_CHECK(height == 200);
    BB_CHECK(block.m_header.m_merkleRoot != rootBefore);
    BB_CHECK(block.m_header.m_merkleRoot == block.BuildMerkleRoot());
    BB_CHECK(block.m_vtx[0].m_vout[0].m_value == TEST_VALUE);

    BB_CHECK(BumpExtraNonce(block));
    BB_CHECK(GetCoinbaseExtraNonce(block.m_vtx[0], &nonce));
    BB_CHECK(nonce == 18);
}

BB_TEST(miner_coinbase_bump_limits)
{
    CBlock empty;
    BB_CHECK(!BumpExtraNonce(empty));
    BB_CHECK(!SetExtraNonce(empty, 1));

    CBlock block;
    block.m_vtx.push_back(CreateCoinbase(9, COINBASE_EXTRA_NONCE_MAX - 1, TEST_VALUE, TestPayTo()));
    BB_CHECK(BumpExtraNonce(block));
    unsigned int nonce = 0;
    BB_CHECK(GetCoinbaseExtraNonce(block.m_vtx[0], &nonce));
    BB_CHECK(nonce == COINBASE_EXTRA_NONCE_MAX);
    // The range ends here.
    BB_CHECK(!BumpExtraNonce(block));

    BB_CHECK(SetExtraNonce(block, 0));
    BB_CHECK(GetCoinbaseExtraNonce(block.m_vtx[0], &nonce));
    BB_CHECK(nonce == 0);
}
// tighten CBlockLocator serialization
