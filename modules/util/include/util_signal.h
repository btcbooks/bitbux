#ifndef BITBUX_UTIL_SIGNAL_H
#define BITBUX_UTIL_SIGNAL_H

// Installs handlers: SIGTERM and SIGINT request shutdown, SIGHUP requests
// that the journal be reopened, SIGPIPE is ignored.
bool InstallSignalHandlers();

// Every long-running loop polls this and returns when it turns true.
bool ShutdownRequested();
void RequestShutdown();

// Clears the shutdown request; used by tests that start and stop services.
void ResetShutdown();

// True once after each SIGHUP.
bool TakeReopenRequest();

// refactor block index lookup
#endif
