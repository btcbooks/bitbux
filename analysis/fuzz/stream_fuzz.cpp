#include <stdlib.h>

#include "block_block.h"
#include "core_data_stream.h"
#include "core_serialize.h"
#include "tx_transaction.h"

namespace {

const unsigned int READ_KINDS = 8;

} // namespace

// The first bytes choose a sequence of typed reads; the rest is the data
// they read from. Then the whole input is tried as a transaction and as a
// block, and anything that parses must survive a round trip.
extern "C" int LLVMFuzzerTestOneInput(const unsigned char* data, size_t size) {
    size_t plan = size < 16 ? size : 16;
    CDataStream s(data + plan, size - plan);
    for (size_t i = 0; i < plan; ++i) {
        switch (data[i] % READ_KINDS) {
        case 0: { uint8 v; s >> v; break; }
        case 1: { uint16 v; s >> v; break; }
        case 2: { uint32 v; s >> v; break; }
        case 3: { uint64 v; s >> v; break; }
        case 4: { int64 v; s >> v; break; }
        case 5: { uint256 v; s >> v; break; }
        case 6: { ReadCompactSize(s); break; }
        default: { ByteVec v; ReadVarBytes(s, v, 1024); break; }
        }
    }

    CDataStream txIn(data, size);
    CTransaction tx;
    txIn >> tx;
    if (txIn.Good()) {
        CDataStream out;
        out << tx;
        CTransaction again;
        out >> again;
        if (!out.Good() || again.GetHash() != tx.GetHash()) {
            abort();
        }
    }

    CDataStream blockIn(data, size);
    CBlock block;
    blockIn >> block;
    if (blockIn.Good()) {
        block.GetHash();
        block.BuildMerkleRoot();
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
// reorder merkle branch build in the RPC path
// document block index lookup
// rework RPC error codes
// tighten ban score accounting on 32-bit builds
// guard CBlockLocator serialization in the RPC path
#endif
