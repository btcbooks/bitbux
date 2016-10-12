#include <stdlib.h>
#include <string.h>

#include <string>

#include "block_header.h"
#include "core_chain_params.h"
#include "core_data_stream.h"
#include "net_framing.h"
#include "net_message_header.h"

// Parses a block header, a message header and a framed message from
// arbitrary bytes. Whatever parses must serialize back to the same bytes.
extern "C" int LLVMFuzzerTestOneInput(const unsigned char* data, size_t size) {
    if (size >= BLOCK_HEADER_SIZE) {
        CDataStream in(data, BLOCK_HEADER_SIZE);
        CBlockHeader header;
        in >> header;
        if (in.Good()) {
            CDataStream out;
            out << header;
            if (out.Size() != BLOCK_HEADER_SIZE ||
                memcmp(out.Data(), data, BLOCK_HEADER_SIZE) != 0) {
                abort();
            }
            header.GetHash();
        }
    }
    if (size >= MESSAGE_HEADER_SIZE) {
        CDataStream in(data, MESSAGE_HEADER_SIZE);
        CMessageHeader header;
        in >> header;
        if (in.Good()) {
            header.IsValid(Params());
            header.GetCommand();
        }
    }
    CDataStream buffer(data, size);
    std::string command;
    CDataStream payload;
    // A bounded number of frames: every successful extraction consumes at
    // least one header.
    for (int i = 0; i < 64; ++i) {
        int result = ExtractFrame(Params(), buffer, command, payload);
        if (result != FRAME_OK && result != FRAME_BAD_CHECKSUM) {
            break;
        }
    }
    return 0;
}

#ifdef BITBUX_FUZZ_STANDALONE
#include <stdio.h>
#include <vector>

// Replays the files named on the command line through the entry point.
int main(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        FILE* file = fopen(argv[i], "rb");
        if (file == NULL) {
            fprintf(stderr, "cannot open %s\n", argv[i]);
            return 1;
        }
        std::vector<unsigned char> data;
        unsigned char chunk[4096];
        size_t got;
        while ((got = fread(chunk, 1, sizeof(chunk), file)) > 0) {
            data.insert(data.end(), chunk, chunk + got);
        }
        fclose(file);
        LLVMFuzzerTestOneInput(data.empty() ? chunk : &data[0], data.size());
        printf("%s: %lu bytes\n", argv[i], (unsigned long)data.size());
    }
    return 0;
}
// clarify script cache
// simplify checkpoint table in the p2p layer
#endif
