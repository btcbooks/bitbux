#include "harness.h"

#include <string.h>
#include <string>

#include "core_chain_params.h"
#include "core_limits.h"
#include "net_framing.h"
#include "net_message_header.h"

namespace {

const size_t LENGTH_OFFSET = MESSAGE_MAGIC_SIZE + MESSAGE_COMMAND_SIZE;
const size_t SAMPLE_PAYLOAD_SIZE = 100;
const unsigned int BITS_PER_BYTE = 8;

ByteVec SamplePayload(size_t len, unsigned char seed) {
    ByteVec v(len);
    for (size_t i = 0; i < len; i++) {
        v[i] = (unsigned char)(seed + i * 7);
    }
    return v;
}

ByteVec MakeFrame(const char* command, const ByteVec& payload) {
    ByteVec frame;
    BuildFrame(Params(), command, payload.empty() ? NULL : &payload[0], payload.size(), frame);
    return frame;
}

// Overwrites the length field of a frame.
void SetFrameLength(ByteVec& frame, uint32 length) {
    for (size_t i = 0; i < 4; i++) {
        frame[LENGTH_OFFSET + i] = (unsigned char)((length >> (BITS_PER_BYTE * i)) & 0xff);
    }
}

bool SameBytes(const CDataStream& s, const ByteVec& expected) {
    if (s.Size() != expected.size()) {
        return false;
    }
    if (expected.empty()) {
        return true;
    }
    return memcmp(s.Data(), &expected[0], expected.size()) == 0;
}

}

BB_TEST(net_framing_exact_frame) {
    ByteVec body = SamplePayload(SAMPLE_PAYLOAD_SIZE, 3);
    ByteVec frame = MakeFrame("tx", body);
    BB_CHECK(frame.size() == MESSAGE_HEADER_SIZE + SAMPLE_PAYLOAD_SIZE);
    BB_CHECK(memcmp(&frame[0], Params().m_magic, MESSAGE_MAGIC_SIZE) == 0);
    BB_CHECK(memcmp(&frame[MESSAGE_HEADER_SIZE], &body[0], body.size()) == 0);

    CDataStream buffer(frame);
    std::string command;
    CDataStream payload;
    BB_CHECK(ExtractFrame(Params(), buffer, command, payload) == FRAME_OK);
    BB_CHECK_EQUAL_STR(command, "tx");
    BB_CHECK(SameBytes(payload, body));
    BB_CHECK(buffer.Empty());
    BB_CHECK(buffer.Good());

    // Nothing left.
    BB_CHECK(ExtractFrame(Params(), buffer, command, payload) == FRAME_INCOMPLETE);
}

BB_TEST(net_framing_build_appends) {
    ByteVec out;
    out.push_back(0xaa);
    ByteVec body = SamplePayload(5, 1);
    BuildFrame(Params(), "ping", &body[0], body.size(), out);
    BB_CHECK(out.size() == 1 + MESSAGE_HEADER_SIZE + body.size());
    BB_CHECK(out[0] == 0xaa);

    CDataStream buffer(&out[1], out.size() - 1);
    std::string command;
    CDataStream payload;
    BB_CHECK(ExtractFrame(Params(), buffer, command, payload) == FRAME_OK);
    BB_CHECK_EQUAL_STR(command, "ping");
    BB_CHECK(SameBytes(payload, body));
}

BB_TEST(net_framing_empty_payload) {
    ByteVec frame = MakeFrame("welcome", ByteVec());
    BB_CHECK(frame.size() == MESSAGE_HEADER_SIZE);

    CDataStream buffer(frame);
    std::string command;
    CDataStream payload;
    // Stale content of the output stream must not survive.
    payload.Write("old", 3);
    BB_CHECK(ExtractFrame(Params(), buffer, command, payload) == FRAME_OK);
    BB_CHECK_EQUAL_STR(command, "welcome");
    BB_CHECK(payload.Empty());
    BB_CHECK(buffer.Empty());
}

BB_TEST(net_framing_two_frames_back_to_back) {
    ByteVec first = SamplePayload(10, 1);
    ByteVec second = SamplePayload(33, 9);
    ByteVec wire = MakeFrame("have", first);
    ByteVec more = MakeFrame("want", second);
    wire.insert(wire.end(), more.begin(), more.end());

    CDataStream buffer(wire);
    std::string command;
    CDataStream payload;
    BB_CHECK(ExtractFrame(Params(), buffer, command, payload) == FRAME_OK);
    BB_CHECK_EQUAL_STR(command, "have");
    BB_CHECK(SameBytes(payload, first));
    BB_CHECK(buffer.Size() == more.size());

    BB_CHECK(ExtractFrame(Params(), buffer, command, payload) == FRAME_OK);
    BB_CHECK_EQUAL_STR(command, "want");
    BB_CHECK(SameBytes(payload, second));
    BB_CHECK(buffer.Empty());

    BB_CHECK(ExtractFrame(Params(), buffer, command, payload) == FRAME_INCOMPLETE);
}

BB_TEST(net_framing_split_delivery) {
    ByteVec body = SamplePayload(40, 5);
    ByteVec frame = MakeFrame("block", body);

    CDataStream buffer;
    std::string command = "untouched";
    CDataStream payload;
    for (size_t i = 0; i + 1 < frame.size(); i++) {
        buffer.Write(&frame[i], 1);
        BB_CHECK(ExtractFrame(Params(), buffer, command, payload) == FRAME_INCOMPLETE);
        // An incomplete message stays in the buffer.
        BB_CHECK(buffer.Size() == i + 1);
    }
    BB_CHECK_EQUAL_STR(command, "untouched");

    buffer.Write(&frame[frame.size() - 1], 1);
    BB_CHECK(ExtractFrame(Params(), buffer, command, payload) == FRAME_OK);
    BB_CHECK_EQUAL_STR(command, "block");
    BB_CHECK(SameBytes(payload, body));
    BB_CHECK(buffer.Empty());
}

BB_TEST(net_framing_header_only_is_incomplete) {
    ByteVec body = SamplePayload(8, 2);
    ByteVec frame = MakeFrame("ping", body);

    CDataStream buffer(&frame[0], MESSAGE_HEADER_SIZE);
    std::string command;
    CDataStream payload;
    BB_CHECK(ExtractFrame(Params(), buffer, command, payload) == FRAME_INCOMPLETE);
    BB_CHECK(buffer.Size() == MESSAGE_HEADER_SIZE);

    CDataStream shortBuffer(&frame[0], MESSAGE_HEADER_SIZE - 1);
    BB_CHECK(ExtractFrame(Params(), shortBuffer, command, payload) == FRAME_INCOMPLETE);

    CDataStream nothing;
    BB_CHECK(ExtractFrame(Params(), nothing, command, payload) == FRAME_INCOMPLETE);
}

BB_TEST(net_framing_bad_magic) {
    ByteVec frame = MakeFrame("ping", SamplePayload(8, 2));
    for (size_t i = 0; i < MESSAGE_MAGIC_SIZE; i++) {
        ByteVec damaged = frame;
        damaged[i] ^= 0x01;
        CDataStream buffer(damaged);
        std::string command;
        CDataStream payload;
        BB_CHECK(ExtractFrame(Params(), buffer, command, payload) == FRAME_BAD_HEADER);
        // Nothing is consumed from an unusable stream.
        BB_CHECK(buffer.Size() == damaged.size());
    }
}

BB_TEST(net_framing_other_network_magic) {
    int other = Params().m_network == NETWORK_MAIN ? NETWORK_REGNET : NETWORK_MAIN;
    ByteVec body = SamplePayload(8, 2);
    ByteVec frame;
    BuildFrame(ParamsFor(other), "ping", &body[0], body.size(), frame);

    std::string command;
    CDataStream payload;
    CDataStream buffer(frame);
    BB_CHECK(ExtractFrame(Params(), buffer, command, payload) == FRAME_BAD_HEADER);

    CDataStream again(frame);
    BB_CHECK(ExtractFrame(ParamsFor(other), again, command, payload) == FRAME_OK);
    BB_CHECK_EQUAL_STR(command, "ping");
}

BB_TEST(net_framing_bad_command) {
    ByteVec frame = MakeFrame("ping", SamplePayload(8, 2));
    std::string command;
    CDataStream payload;

    // Control character inside the name.
    ByteVec control = frame;
    control[MESSAGE_MAGIC_SIZE + 1] = 0x01;
    CDataStream a(control);
    BB_CHECK(ExtractFrame(Params(), a, command, payload) == FRAME_BAD_HEADER);

    // Byte above the ASCII range.
    ByteVec high = frame;
    high[MESSAGE_MAGIC_SIZE] = 0xf0;
    CDataStream b(high);
    BB_CHECK(ExtractFrame(Params(), b, command, payload) == FRAME_BAD_HEADER);

    // Text after the zero padding started.
    ByteVec padded = frame;
    padded[MESSAGE_MAGIC_SIZE + MESSAGE_COMMAND_SIZE - 1] = 'z';
    CDataStream c(padded);
    BB_CHECK(ExtractFrame(Params(), c, command, payload) == FRAME_BAD_HEADER);

    // No name at all.
    ByteVec blank = frame;
    memset(&blank[MESSAGE_MAGIC_SIZE], 0, MESSAGE_COMMAND_SIZE);
    CDataStream d(blank);
    BB_CHECK(ExtractFrame(Params(), d, command, payload) == FRAME_BAD_HEADER);
}

BB_TEST(net_framing_oversize_length) {
    ByteVec frame = MakeFrame("block", SamplePayload(8, 2));
    std::string command;
    CDataStream payload;

    ByteVec over = frame;
    SetFrameLength(over, MAX_MESSAGE_PAYLOAD + 1);
    CDataStream a(over);
    BB_CHECK(ExtractFrame(Params(), a, command, payload) == FRAME_OVERSIZE);
    BB_CHECK(a.Size() == over.size());

    ByteVec huge = frame;
    SetFrameLength(huge, 0xffffffffu);
    CDataStream b(huge);
    BB_CHECK(ExtractFrame(Params(), b, command, payload) == FRAME_OVERSIZE);

    // The largest allowed length is merely waiting for its payload.
    ByteVec limit = frame;
    SetFrameLength(limit, MAX_MESSAGE_PAYLOAD);
    CDataStream c(limit);
    BB_CHECK(ExtractFrame(Params(), c, command, payload) == FRAME_INCOMPLETE);
}

BB_TEST(net_framing_corrupted_payload) {
    ByteVec body = SamplePayload(SAMPLE_PAYLOAD_SIZE, 4);
    ByteVec frame = MakeFrame("tx", body);
    ByteVec next = MakeFrame("ping", SamplePayload(8, 6));

    // Damage the first, a middle and the last payload byte in turn.
    size_t spots[3];
    spots[0] = MESSAGE_HEADER_SIZE;
    spots[1] = MESSAGE_HEADER_SIZE + SAMPLE_PAYLOAD_SIZE / 2;
    spots[2] = frame.size() - 1;
    for (size_t i = 0; i < 3; i++) {
        ByteVec wire = frame;
        wire[spots[i]] ^= 0x80;
        wire.insert(wire.end(), next.begin(), next.end());

        CDataStream buffer(wire);
        std::string command;
        CDataStream payload;
        BB_CHECK(ExtractFrame(Params(), buffer, command, payload) == FRAME_BAD_CHECKSUM);
        // The damaged message is gone, the following one is intact.
        BB_CHECK(buffer.Size() == next.size());
        BB_CHECK(payload.Empty());
        BB_CHECK(ExtractFrame(Params(), buffer, command, payload) == FRAME_OK);
        BB_CHECK_EQUAL_STR(command, "ping");
        BB_CHECK(buffer.Empty());
    }
}

BB_TEST(net_framing_corrupted_checksum_field) {
    ByteVec frame = MakeFrame("tx", SamplePayload(16, 4));
    frame[MESSAGE_HEADER_SIZE - 1] ^= 0x01;
    CDataStream buffer(frame);
    std::string command;
    CDataStream payload;
    BB_CHECK(ExtractFrame(Params(), buffer, command, payload) == FRAME_BAD_CHECKSUM);
    BB_CHECK(buffer.Empty());

    // An empty message with a wrong checksum is dropped as well.
    ByteVec empty = MakeFrame("welcome", ByteVec());
    empty[MESSAGE_HEADER_SIZE - MESSAGE_CHECKSUM_SIZE] ^= 0x01;
    CDataStream second(empty);
    BB_CHECK(ExtractFrame(Params(), second, command, payload) == FRAME_BAD_CHECKSUM);
    BB_CHECK(second.Empty());
}

BB_TEST(net_framing_shortened_length_fails_checksum) {
    // A length field smaller than the real payload selects a prefix whose
    // checksum cannot match.
    ByteVec frame = MakeFrame("tx", SamplePayload(16, 4));
    SetFrameLength(frame, 15);
    CDataStream buffer(frame);
    std::string command;
    CDataStream payload;
    BB_CHECK(ExtractFrame(Params(), buffer, command, payload) == FRAME_BAD_CHECKSUM);
    BB_CHECK(buffer.Size() == 1);
}

BB_TEST(net_framing_result_names) {
    BB_CHECK_EQUAL_STR(std::string(FrameResultString(FRAME_OK)), "ok");
    BB_CHECK_EQUAL_STR(std::string(FrameResultString(FRAME_INCOMPLETE)), "incomplete");
    BB_CHECK_EQUAL_STR(std::string(FrameResultString(FRAME_BAD_HEADER)), "bad header");
    BB_CHECK_EQUAL_STR(std::string(FrameResultString(FRAME_OVERSIZE)), "oversize");
    BB_CHECK_EQUAL_STR(std::string(FrameResultString(FRAME_BAD_CHECKSUM)), "bad checksum");
    BB_CHECK_EQUAL_STR(std::string(FrameResultString(99)), "unknown");
    BB_CHECK_EQUAL_STR(std::string(FrameResultString(-1)), "unknown");
}
// inline chain reorg walk in the p2p layer
// tidy addr relay under load
// clean up checkqueue batching
// rename CBlockLocator serialization
// relax checkqueue batching
// inline fee estimation sample
// consolidate fee estimation sample
// trim ban score accounting under load
