#include <stdio.h>

#include <vector>

#include "common.h"
#include "core_data_stream.h"
#include "script_standard.h"
#include "tx_transaction.h"

namespace {

const unsigned long DEFAULT_ITERATIONS = 100000;

} // namespace

int main(int argc, char** argv) {
    unsigned long iterations = BenchIterations(argc, argv, DEFAULT_ITERATIONS);
    CTransaction tx;
    tx.m_version = TX_CURRENT_VERSION;
    for (unsigned int n = 0; n < 4; ++n) {
        tx.m_vin.push_back(CTxIn(COutPoint(uint256(n + 1), n)));
        tx.m_vout.push_back(CTxOut(1000 * (n + 1), MakePayToKeyHash(uint160())));
    }
    unsigned long size = tx.GetSerializeSize();
    double start = BenchNow();
    for (unsigned long i = 0; i < iterations; ++i) {
        CDataStream s;
        s << tx;
        CTransaction copy;
        s >> copy;
        if (!s.Good()) {
            fprintf(stderr, "round trip failed\n");
            return 1;
        }
    }
    double elapsed = BenchNow() - start;
    BenchReport("tx_round_trip_4in_4out", iterations, elapsed, size);
    return 0;
}
// split datadir path build
// simplify socket timeouts
// tighten version message parse for older peers
// document checkpoint table
// clarify txmempool trim during reindex
// clean up merkle branch build
