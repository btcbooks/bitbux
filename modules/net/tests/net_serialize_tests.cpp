#include "harness.h"

#include <string.h>
#include <set>
#include <string>

#include "core_chain_params.h"
#include "core_limits.h"
#include "core_serialize.h"
#include "net_address.h"
#include "net_inv.h"
#include "net_message_header.h"

namespace {

const size_t SERVICE_WIRE_SIZE = 6;
const size_t ADDRESS_WIRE_SIZE = 18;
const size_t INV_WIRE_SIZE = 36;
const size_t HEADER_LENGTH_OFFSET = 16;

CService SampleService() {
    unsigned char ip[NET_IPV4_SIZE] = { 1, 2, 3, 4 };
    // 0x1e85 == 7813
    return CService(ip, 0x1e85);
}

}

BB_TEST(net_serialize_service_layout) {
    CDataStream s;
    s << SampleService();
    BB_CHECK(s.Size() == SERVICE_WIRE_SIZE);
    const unsigned char* p = s.Data();
    BB_CHECK(p[0] == 1 && p[1] == 2 && p[2] == 3 && p[3] == 4);
    // The port travels most significant byte first.
    BB_CHECK(p[4] == 0x1e);
    BB_CHECK(p[5] == 0x85);
}

BB_TEST(net_serialize_service_roundtrip) {
    CDataStream s;
    CService in = SampleService();
    s << in;
    CService out;
    s >> out;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(out == in);

    unsigned char ff[NET_IPV4_SIZE] = { 255, 255, 255, 255 };
    CService edge(ff, 65535);
    CDataStream t;
    t << edge << CService();
    CService a;
    CService b = SampleService();
    t >> a >> b;
    BB_CHECK(t.Good());
    BB_CHECK(a == edge);
    BB_CHECK(b.IsNull());
}

BB_TEST(net_serialize_service_truncated) {
    CDataStream full;
    full << SampleService();
    for (size_t len = 0; len < SERVICE_WIRE_SIZE; len++) {
        CDataStream cut(full.Data(), len);
        CService out = SampleService();
        cut >> out;
        BB_CHECK(!cut.Good());
        BB_CHECK(out.IsNull());
    }
}

BB_TEST(net_serialize_address_roundtrip) {
    CAddress empty;
    BB_CHECK(empty.m_service.IsNull());
    BB_CHECK(empty.m_services == 0);
    BB_CHECK(empty.m_time == 0);

    CAddress in(SampleService(), NODE_LEDGER, 0x01020304u);
    CDataStream s;
    s << in;
    BB_CHECK(s.Size() == ADDRESS_WIRE_SIZE);
    // Time first, least significant byte first.
    BB_CHECK(s.Data()[0] == 0x04 && s.Data()[3] == 0x01);
    // Then the service bits.
    BB_CHECK(s.Data()[4] == 0x01 && s.Data()[11] == 0x00);

    CAddress out;
    s >> out;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(out.m_service == in.m_service);
    BB_CHECK(out.m_services == in.m_services);
    BB_CHECK(out.m_time == in.m_time);

    CAddress big(SampleService(), 0xffffffffffffffffULL, 0xffffffffu);
    CDataStream t;
    t << big;
    CAddress back;
    t >> back;
    BB_CHECK(t.Good());
    BB_CHECK(back.m_services == 0xffffffffffffffffULL);
    BB_CHECK(back.m_time == 0xffffffffu);
}

BB_TEST(net_serialize_address_truncated) {
    CAddress in(SampleService(), NODE_LEDGER, 77);
    CDataStream full;
    full << in;
    CDataStream cut(full.Data(), ADDRESS_WIRE_SIZE - 1);
    CAddress out;
    cut >> out;
    BB_CHECK(!cut.Good());
}

BB_TEST(net_serialize_inv_basics) {
    CInv none;
    BB_CHECK(none.m_type == 0);
    BB_CHECK(none.m_hash.IsNull());
    BB_CHECK(!none.IsKnownType());

    uint256 h(0x1122334455667788ULL);
    CInv tx(INV_TX, h);
    CInv block(INV_BLOCK, h);
    CInv odd(3, h);
    BB_CHECK(tx.IsKnownType());
    BB_CHECK(block.IsKnownType());
    BB_CHECK(!odd.IsKnownType());

    BB_CHECK_EQUAL_STR(tx.ToString(), std::string("tx ") + h.GetHex());
    BB_CHECK_EQUAL_STR(block.ToString(), std::string("block ") + h.GetHex());
    BB_CHECK(odd.ToString().find(h.GetHex()) != std::string::npos);
    BB_CHECK(odd.ToString() != tx.ToString());
}

BB_TEST(net_serialize_inv_ordering) {
    uint256 low(1);
    uint256 high(2);
    CInv a(INV_TX, low);
    CInv b(INV_TX, high);
    CInv c(INV_BLOCK, low);

    BB_CHECK(a == CInv(INV_TX, low));
    BB_CHECK(!(a == b));
    BB_CHECK(!(a == c));

    BB_CHECK(a < b);
    BB_CHECK(!(b < a));
    BB_CHECK(!(a < a));
    // The kind is compared before the hash.
    BB_CHECK(b < c);
    BB_CHECK(!(c < b));

    std::set<CInv> known;
    known.insert(a);
    known.insert(b);
    known.insert(c);
    known.insert(CInv(INV_TX, low));
    BB_CHECK(known.size() == 3);
    BB_CHECK(known.count(c) == 1);
    BB_CHECK(known.count(CInv(INV_BLOCK, high)) == 0);
}

BB_TEST(net_serialize_inv_roundtrip) {
    uint256 h(0xa1b2c3d4e5f60718ULL);
    CInv in(INV_BLOCK, h);
    CDataStream s;
    s << in;
    BB_CHECK(s.Size() == INV_WIRE_SIZE);
    BB_CHECK(s.Data()[0] == 2 && s.Data()[1] == 0 && s.Data()[2] == 0 && s.Data()[3] == 0);
    BB_CHECK(memcmp(s.Data() + 4, h.begin(), uint256::WIDTH) == 0);

    CInv out;
    s >> out;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(out == in);

    CDataStream full;
    full << in;
    CDataStream cut(full.Data(), INV_WIRE_SIZE - 1);
    CInv broken;
    cut >> broken;
    BB_CHECK(!cut.Good());
}

BB_TEST(net_serialize_header_layout) {
    const CChainParams& params = Params();
    CMessageHeader header(params, "ping", 0x01020304u);
    unsigned char body[3] = { 7, 8, 9 };
    header.SetChecksum(body, sizeof(body));

    CDataStream s;
    s << header;
    BB_CHECK(s.Size() == MESSAGE_HEADER_SIZE);
    BB_CHECK(MESSAGE_MAGIC_SIZE + MESSAGE_COMMAND_SIZE + 4 + MESSAGE_CHECKSUM_SIZE ==
             MESSAGE_HEADER_SIZE);

    const unsigned char* p = s.Data();
    BB_CHECK(memcmp(p, params.m_magic, MESSAGE_MAGIC_SIZE) == 0);
    BB_CHECK(memcmp(p + MESSAGE_MAGIC_SIZE, "ping\0\0\0\0\0\0\0\0", MESSAGE_COMMAND_SIZE) == 0);
    BB_CHECK(p[HEADER_LENGTH_OFFSET] == 0x04);
    BB_CHECK(p[HEADER_LENGTH_OFFSET + 1] == 0x03);
    BB_CHECK(p[HEADER_LENGTH_OFFSET + 2] == 0x02);
    BB_CHECK(p[HEADER_LENGTH_OFFSET + 3] == 0x01);
    BB_CHECK(memcmp(p + HEADER_LENGTH_OFFSET + 4, header.m_checksum, MESSAGE_CHECKSUM_SIZE) == 0);

    CMessageHeader out;
    s >> out;
    BB_CHECK(s.Good());
    BB_CHECK(s.Empty());
    BB_CHECK(memcmp(out.m_magic, header.m_magic, MESSAGE_MAGIC_SIZE) == 0);
    BB_CHECK(memcmp(out.m_command, header.m_command, MESSAGE_COMMAND_SIZE) == 0);
    BB_CHECK(out.m_length == header.m_length);
    BB_CHECK(memcmp(out.m_checksum, header.m_checksum, MESSAGE_CHECKSUM_SIZE) == 0);
    BB_CHECK_EQUAL_STR(out.GetCommand(), "ping");
}

BB_TEST(net_serialize_header_truncated) {
    CMessageHeader header(Params(), "ping", 5);
    CDataStream full;
    full << header;
    CDataStream cut(full.Data(), MESSAGE_HEADER_SIZE - 1);
    CMessageHeader out(Params(), "tx", 9);
    cut >> out;
    BB_CHECK(!cut.Good());
    BB_CHECK(out.m_length == 0);
    BB_CHECK_EQUAL_STR(out.GetCommand(), "");
}

BB_TEST(net_serialize_header_validity) {
    const CChainParams& params = Params();

    CMessageHeader blank;
    BB_CHECK(!blank.IsValid(params));
    BB_CHECK(!blank.IsCommandValid());
    BB_CHECK_EQUAL_STR(blank.GetCommand(), "");

    CMessageHeader good(params, "hello", 0);
    BB_CHECK(good.IsValid(params));
    BB_CHECK(good.IsMagicValid(params));
    BB_CHECK(good.IsCommandValid());

    // The other network uses a different magic.
    int other = params.m_network == NETWORK_MAIN ? NETWORK_REGNET : NETWORK_MAIN;
    BB_CHECK(!good.IsValid(ParamsFor(other)));
    BB_CHECK(!good.IsMagicValid(ParamsFor(other)));

    // Payload length boundary.
    CMessageHeader atLimit(params, "block", MAX_MESSAGE_PAYLOAD);
    BB_CHECK(atLimit.IsValid(params));
    CMessageHeader overLimit(params, "block", MAX_MESSAGE_PAYLOAD + 1);
    BB_CHECK(!overLimit.IsValid(params));
    BB_CHECK(overLimit.IsCommandValid());

    // A command using the whole field has no terminating zero.
    CMessageHeader full(params, "abcdefghijkl", 0);
    BB_CHECK(full.IsValid(params));
    BB_CHECK_EQUAL_STR(full.GetCommand(), "abcdefghijkl");

    // Longer names are cut to the field width.
    CMessageHeader cut(params, "abcdefghijklmnop", 0);
    BB_CHECK_EQUAL_STR(cut.GetCommand(), "abcdefghijkl");

    CMessageHeader noName(params, "", 0);
    BB_CHECK(!noName.IsValid(params));
    CMessageHeader nullName(params, NULL, 0);
    BB_CHECK(!nullName.IsValid(params));

    CMessageHeader space(params, "pi ng", 0);
    BB_CHECK(!space.IsValid(params));

    CMessageHeader control(params, "ping", 0);
    control.m_command[1] = 0x07;
    BB_CHECK(!control.IsValid(params));

    CMessageHeader highBit(params, "ping", 0);
    highBit.m_command[0] = (char)0xc8;
    BB_CHECK(!highBit.IsValid(params));

    CMessageHeader afterPadding(params, "ping", 0);
    afterPadding.m_command[MESSAGE_COMMAND_SIZE - 1] = 'x';
    BB_CHECK(!afterPadding.IsValid(params));
}

BB_TEST(net_serialize_header_checksum) {
    CMessageHeader header(Params(), "tx", 4);
    unsigned char zero[MESSAGE_CHECKSUM_SIZE] = { 0, 0, 0, 0 };
    BB_CHECK(memcmp(header.m_checksum, zero, MESSAGE_CHECKSUM_SIZE) == 0);

    unsigned char body[4] = { 1, 2, 3, 4 };
    header.SetChecksum(body, sizeof(body));
    BB_CHECK(header.CheckChecksum(body, sizeof(body)));

    unsigned char changed[4] = { 1, 2, 3, 5 };
    BB_CHECK(!header.CheckChecksum(changed, sizeof(changed)));
    BB_CHECK(!header.CheckChecksum(body, sizeof(body) - 1));

    // Empty payload, with and without a pointer.
    CMessageHeader empty(Params(), "welcome", 0);
    empty.SetChecksum(NULL, 0);
    BB_CHECK(empty.CheckChecksum(NULL, 0));
    BB_CHECK(empty.CheckChecksum(body, 0));
    BB_CHECK(!empty.CheckChecksum(body, 1));
    BB_CHECK(memcmp(empty.m_checksum, header.m_checksum, MESSAGE_CHECKSUM_SIZE) != 0);

    header.SetNull();
    BB_CHECK(header.m_length == 0);
    BB_CHECK(memcmp(header.m_checksum, zero, MESSAGE_CHECKSUM_SIZE) == 0);
}
// split shutdown sequence on 32-bit builds
// guard miner policy check during reindex
