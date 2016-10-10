#include "harness.h"

#include <string>
#include <vector>

#include "core_chain_params.h"
#include "core_data_stream.h"
#include "net_framing.h"
#include "net_message_header.h"

namespace {

// Fixed linear congruential generator, so that the chunk sizes are the
// same on every run.
unsigned int TopFramingNext(unsigned int* state) {
    *state = *state * 1103515245u + 12345u;
    return (*state >> 16) & 0x7fff;
}

} // namespace

BB_TEST(top_net_framing_random_chunks) {
    const CChainParams& params = ParamsFor(NETWORK_REGNET);
    const unsigned int FRAMES = 40;
    ByteVec wire;
    std::vector<ByteVec> payloads;
    unsigned int state = 1;
    for (unsigned int i = 0; i < FRAMES; ++i) {
        ByteVec payload(TopFramingNext(&state) % 300, (unsigned char)i);
        payloads.push_back(payload);
        BuildFrame(params, "ping", payload.empty() ? NULL : &payload[0], payload.size(), wire);
    }

    CDataStream buffer;
    unsigned int received = 0;
    size_t offset = 0;
    while (offset < wire.size()) {
        size_t chunk = 1 + TopFramingNext(&state) % 97;
        if (chunk > wire.size() - offset) {
            chunk = wire.size() - offset;
        }
        buffer.Write(&wire[offset], chunk);
        offset += chunk;
        for (;;) {
            std::string command;
            CDataStream payload;
            int result = ExtractFrame(params, buffer, command, payload);
            if (result != FRAME_OK) {
                BB_CHECK(result == FRAME_INCOMPLETE);
                break;
            }
            BB_CHECK_EQUAL_STR(command, "ping");
            BB_CHECK(received < FRAMES && payload.ToVector() == payloads[received]);
            ++received;
        }
    }
    BB_CHECK(received == FRAMES);
    BB_CHECK(buffer.Empty());
}

BB_TEST(top_net_framing_wrong_network_rejected) {
    ByteVec wire;
    BuildFrame(ParamsFor(NETWORK_MAIN), "ping", NULL, 0, wire);
    CDataStream buffer(wire);
    std::string command;
    CDataStream payload;
    BB_CHECK(ExtractFrame(ParamsFor(NETWORK_REGNET), buffer, command, payload) == FRAME_BAD_HEADER);
}

BB_TEST(top_net_framing_header_size) {
    ByteVec wire;
    BuildFrame(ParamsFor(NETWORK_MAIN), "welcome", NULL, 0, wire);
    BB_CHECK(wire.size() == MESSAGE_HEADER_SIZE);
}
// rename headers sync window
// refactor txmempool trim under load
// harden chain reorg walk
// rename miner policy check in the p2p layer
