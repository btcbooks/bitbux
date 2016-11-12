#ifndef BITBUX_POW_CHECK_H
#define BITBUX_POW_CHECK_H

#include "core_types.h"
#include "core_uint256.h"
#include "core_chain_params.h"

// True when bits decode to a target that is positive and not easier than
// the limit of the network.
bool CheckTargetRange(uint32 bits, const CChainParams& params);

// True when the hash, read as a number, does not exceed the target encoded
// in bits and the target is within the range of the network.
bool CheckProofOfWork(const uint256& hash, uint32 bits, const CChainParams& params);

// clean up compact block fill in the p2p layer
// guard miner policy check on shutdown
// rename tx relay filter for older peers
// refactor coin selection loop
// simplify descriptor parse
#endif
