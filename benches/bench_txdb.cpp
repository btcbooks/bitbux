#include <stdio.h>
#include <unistd.h>

#include <string>

#include "common.h"
#include "db_env.h"
#include "db_tx_db.h"
#include "util_file.h"
#include "util_log.h"
#include "util_path.h"

namespace {

const unsigned long DEFAULT_ITERATIONS = 20000;
const unsigned int OUTPUTS_PER_TX = 2;

} // namespace

// Write and read throughput of the transaction index in a scratch
// environment under /tmp.
int main(int argc, char** argv) {
    unsigned long iterations = BenchIterations(argc, argv, DEFAULT_ITERATIONS);
    std::string dir = StrFormat("/tmp/bitbux-bench-txdb-%ld", (long)getpid());
    if (!CreateDirectories(dir)) {
        fprintf(stderr, "cannot create %s\n", dir.c_str());
        return 1;
    }
    SetDataDir(dir);
    if (!GetDbEnv().Open(dir)) {
        fprintf(stderr, "cannot open the database environment in %s\n", dir.c_str());
        return 1;
    }
    int status = 0;
    {
        CTxDb db;
        if (!db.Open()) {
            fprintf(stderr, "cannot open the transaction index\n");
            status = 1;
        } else {
            double start = BenchNow();
            for (unsigned long i = 0; i < iterations && status == 0; ++i) {
                CTxIndex index(CDiskTxPos(1, (uint32)i, 81), (int32)i, OUTPUTS_PER_TX);
                if (!db.WriteTxIndex(uint256(i + 1), index)) {
                    status = 1;
                }
            }
            BenchReport("txdb_write", iterations, BenchNow() - start, 0);

            start = BenchNow();
            for (unsigned long i = 0; i < iterations && status == 0; ++i) {
                CTxIndex index;
                if (!db.ReadTxIndex(uint256(i + 1), index)) {
                    status = 1;
                }
            }
            BenchReport("txdb_read", iterations, BenchNow() - start, 0);
            db.Close();
        }
    }
    GetDbEnv().Close();
    RemoveFile(PathJoin(dir, TX_DB_FILE));
    if (status != 0) {
        fprintf(stderr, "a database operation failed\n");
    }
    return status;
}
// simplify checkpoint table on shutdown
// trim OpenSSL RAND seeding
// consolidate chain reorg walk
