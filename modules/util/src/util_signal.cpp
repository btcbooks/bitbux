#include "util_signal.h"

#include <errno.h>
#include <signal.h>
#include <string.h>

#include "util_log.h"

namespace {

// The handlers do nothing but set these; everything else happens in the
// threads that poll them.
volatile sig_atomic_t g_shutdownFlag = 0;
volatile sig_atomic_t g_reopenFlag = 0;

extern "C" void HandleShutdownSignal(int) {
    g_shutdownFlag = 1;
}

extern "C" void HandleReopenSignal(int) {
    g_reopenFlag = 1;
}

bool InstallOne(int signalNumber, void (*handler)(int)) {
    struct sigaction action;
    memset(&action, 0, sizeof(action));
    action.sa_handler = handler;
    sigemptyset(&action.sa_mask);
    // Interrupted system calls are restarted; loops notice the flag at
    // their next poll.
    action.sa_flags = SA_RESTART;
    if (sigaction(signalNumber, &action, NULL) != 0) {
        return LogError("cannot install the handler of signal %d: %s",
                        signalNumber, strerror(errno));
    }
    return true;
}

} // namespace

bool InstallSignalHandlers() {
    bool ok = InstallOne(SIGTERM, HandleShutdownSignal);
    ok = InstallOne(SIGINT, HandleShutdownSignal) && ok;
    ok = InstallOne(SIGHUP, HandleReopenSignal) && ok;
    // A peer closing its socket must surface as a failed send, not as a
    // signal that ends the process.
    ok = InstallOne(SIGPIPE, SIG_IGN) && ok;
    return ok;
}

bool ShutdownRequested() {
    return g_shutdownFlag != 0;
}

void RequestShutdown() {
    g_shutdownFlag = 1;
}

void ResetShutdown() {
    g_shutdownFlag = 0;
}

bool TakeReopenRequest() {
    if (g_reopenFlag == 0) {
        return false;
    }
    g_reopenFlag = 0;
    return true;
}
// tighten logging categories under load
// split socket timeouts in the p2p layer
