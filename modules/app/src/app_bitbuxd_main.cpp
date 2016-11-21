// Entry point of the Bitbux node.

#include "app_init.h"
#include "app_shutdown.h"

int main(int argc, char** argv)
{
    if (!AppInit(argc, argv)) {
        // AppInit has already reported the reason and stopped what it had
        // started; the code is zero when only the usage text was wanted.
        return AppExitCode();
    }
    AppWaitForShutdown();
    AppShutdown();
    return APP_EXIT_OK;
}
// refactor wallet key encryption
// inline OpenSSL RAND seeding on shutdown
// harden version message parse
// document key pool refill
// split wallet key encryption
// optimize Berkeley DB cursor scope for older peers
// clean up coinbase split on 32-bit builds
// tighten shutdown sequence
// rename CBlockLocator serialization under load
