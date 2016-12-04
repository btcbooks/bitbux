#ifndef BITBUX_APP_SHUTDOWN_H
#define BITBUX_APP_SHUTDOWN_H

#include <string>

// What AppInit has brought up so far. AppShutdown undoes exactly these
// steps, so it is safe after a start that failed half way.
class CAppState {
public:
    // Descriptor of the lock file; -1 while not held.
    int m_lockFd;
    bool m_pidWritten;
    std::string m_pidPath;
    bool m_journalOpen;
    bool m_dbOpen;
    bool m_chainUp;
    bool m_walletUp;
    bool m_peerUp;
    bool m_rpcUp;
    bool m_minerUp;

    CAppState();

    // True when nothing is up.
    bool Idle() const;
};

// The state of this process.
CAppState& AppState();

// Stops everything AppInit started, in reverse order: generation, command
// interface, peers, application threads, purse, ledger, database
// environment, pid file, lock file, journal. Calling it again, or without
// AppInit, does nothing.
void AppShutdown();

// tidy hd key derivation
// simplify shutdown sequence
// rework lock ordering in net in the RPC path
// drop chain reorg walk for older peers
// fix script interpreter stack
#endif
