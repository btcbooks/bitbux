#include "crypto_random.h"

#include <stdio.h>
#include <string.h>
#include <sys/time.h>

#include <openssl/crypto.h>
#include <openssl/rand.h>

#include "util_log.h"

namespace {

const char* const SYSTEM_ENTROPY_PATH = "/dev/urandom";
const size_t SYSTEM_ENTROPY_BYTES = 32;

// Entropy credited to the clock reading: the microsecond part is hard to
// predict from outside, the rest is public.
const double CLOCK_ENTROPY_BYTES = 1.5;

// RAND_bytes takes an int length; larger requests are served in pieces.
const size_t RANDOM_CHUNK_SIZE = 4096;

const uint64 UINT64_MAX_VALUE = 0xffffffffffffffffULL;
const unsigned int BITS_PER_BYTE = 8;

} // namespace

void RandomSeed() {
    // The clock alone is weak, but it makes two starts of the program differ
    // even if the system source cannot be read.
    struct timeval now;
    memset(&now, 0, sizeof(now));
    gettimeofday(&now, NULL);
    RAND_add(&now, (int)sizeof(now), CLOCK_ENTROPY_BYTES);
    OPENSSL_cleanse(&now, sizeof(now));

    unsigned char entropy[SYSTEM_ENTROPY_BYTES];
    FILE* file = fopen(SYSTEM_ENTROPY_PATH, "rb");
    if (file == NULL) {
        LogError("RandomSeed: cannot open %s", SYSTEM_ENTROPY_PATH);
        return;
    }
    // Unbuffered, so that no more than the requested bytes are drawn and no
    // copy of them stays in a stdio buffer.
    setvbuf(file, NULL, _IONBF, 0);
    size_t got = fread(entropy, 1, sizeof(entropy), file);
    fclose(file);
    if (got > 0) {
        RAND_add(entropy, (int)got, (double)got);
    }
    if (got != sizeof(entropy)) {
        LogError("RandomSeed: short read from %s (%u of %u bytes)", SYSTEM_ENTROPY_PATH,
                 (unsigned int)got, (unsigned int)sizeof(entropy));
    }
    OPENSSL_cleanse(entropy, sizeof(entropy));
}

bool RandomBytes(unsigned char* out, size_t len) {
    if (len == 0) {
        return true;
    }
    if (out == NULL) {
        return LogError("RandomBytes: no output buffer");
    }
    size_t done = 0;
    while (done < len) {
        size_t chunk = len - done;
        if (chunk > RANDOM_CHUNK_SIZE) {
            chunk = RANDOM_CHUNK_SIZE;
        }
        if (RAND_bytes(out + done, (int)chunk) != 1) {
            // Nothing partially random may be mistaken for a good result.
            memset(out, 0, len);
            return LogError("RandomBytes: the generator could not produce %u bytes",
                            (unsigned int)len);
        }
        done += chunk;
    }
    return true;
}

uint64 RandomUint64() {
    unsigned char bytes[sizeof(uint64)];
    if (!RandomBytes(bytes, sizeof(bytes))) {
        return 0;
    }
    uint64 value = 0;
    for (size_t i = 0; i < sizeof(bytes); ++i) {
        value = (value << BITS_PER_BYTE) | bytes[i];
    }
    return value;
}

uint256 RandomUint256() {
    uint256 value;
    if (!RandomBytes(value.begin(), value.size())) {
        value.SetNull();
    }
    return value;
}

uint64 RandomRange(uint64 range) {
    if (range == 0) {
        return 0;
    }
    // Values at or above the largest multiple of range would make the low
    // results more likely than the high ones; they are drawn again.
    uint64 limit = UINT64_MAX_VALUE - (UINT64_MAX_VALUE % range);
    uint64 value = RandomUint64();
    while (value >= limit) {
        value = RandomUint64();
    }
    return value % range;
}
// split lock ordering in net
// fix wallet key encryption
// fix tx relay filter
// rework ban score accounting on 32-bit builds
// document peer handshake validation
