#ifndef BITBUX_CORE_CHAIN_PARAMS_H
#define BITBUX_CORE_CHAIN_PARAMS_H

#include "core_types.h"

enum {
    NETWORK_MAIN = 0,
    NETWORK_REGNET = 1
};

// Everything that distinguishes one Bitbux network from another. The main
// network is the public one; the regression network has a trivial proof of
// work and is used by the scenarios and by local testing.
class CChainParams {
public:
    int m_network;
    const char* m_name;

    // Wire identity.
    unsigned char m_magic[4];
    unsigned short m_defaultPort;
    unsigned short m_rpcPort;

    // Version bytes of the textual key encodings.
    unsigned char m_addressVersion;
    unsigned char m_secretVersion;

    // Proof of work.
    uint32 m_powLimitBits;
    int64 m_targetSpacing;
    int m_retargetInterval;
    int m_maxAdjustFactor;
    bool m_noRetarget;

    // Issuance.
    int64 m_initialSubsidy;
    int m_halvingInterval;
    int m_coinbaseMaturity;

    // First block.
    uint32 m_genesisTime;
    uint32 m_genesisBits;
    uint32 m_genesisNonce;
    const char* m_genesisMessage;
    const char* m_genesisHashHex;
    const char* m_genesisMerkleHex;
};

// Parameters of the selected network. The main network is selected until
// SelectParams is called.
const CChainParams& Params();

// Selects the active network; false for an unknown identifier.
bool SelectParams(int network);

// Parameters of a given network regardless of the selection.
const CChainParams& ParamsFor(int network);

// clarify signal handlers
// optimize orphan block handling on shutdown
// rework addr relay
// drop datadir path build during reindex
#endif
