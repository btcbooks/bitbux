#ifndef BITBUX_CHAIN_TEST_UTIL_H
#define BITBUX_CHAIN_TEST_UTIL_H

#include <string>
#include <vector>

#include "core_types.h"
#include "core_uint256.h"
#include "crypto_key.h"
#include "script_script.h"
#include "tx_transaction.h"
#include "block_block.h"
#include "chain_block_index.h"
#include "chain_listener.h"

// Helpers shared by the tests of the chain module: a regression-network
// ledger in a scratch directory and hand-built blocks and transactions.

// Seconds the test clock runs ahead of the first block.
static const long long CHAIN_TEST_CLOCK_LEAD = 3600;

// Nonces tried when solving a block; far more than the regression network
// ever needs.
static const uint32 CHAIN_TEST_MAX_NONCE = 1000000;

// Fee paid by the transactions the helpers build, in grains.
static const int64 CHAIN_TEST_FEE = 10000;

// Selects the regression network, fixes the clock, creates a scratch data
// directory and opens the ledger in it. Returns the directory; the caller
// checks ChainInitialized() and always calls ChainTestCloseLedger.
std::string ChainTestOpenLedger(const char* tag);

// Closes the ledger and the database environment, restores the clock and
// the main network and removes the directory.
void ChainTestCloseLedger(const std::string& dir);

// Pay-to-key-hash script for the key.
CScript ChainTestKeyScript(const CKey& key);

// Coinbase committing to the height, with a second number that makes
// otherwise equal coinbases differ.
CTransaction ChainTestCoinbase(int height, unsigned int extraNonce, int64 value,
                               const CScript& payTo);

// Earliest timestamp acceptable after the parent that is not behind the
// clock.
uint32 ChainTestNextTime(const CBlockIndex* parent);

// Searches the nonce of the header as it stands. With wantValid false it
// looks for a nonce that fails the proof of work instead.
bool ChainTestFindNonce(CBlock& block, bool wantValid);

// Block with a coinbase of the given value followed by the given
// transactions; Merkle root and nonce are filled in.
CBlock ChainTestBlockAt(const uint256& prevHash, int height, uint32 time,
                        unsigned int extraNonce, int64 coinbaseValue,
                        const CScript& payTo, const std::vector<CTransaction>& txs);

// Valid block on top of a known block: the coinbase claims the subsidy
// plus the given fees.
CBlock ChainTestBlockOn(const CBlockIndex* parent, unsigned int extraNonce,
                        const CScript& payTo, const std::vector<CTransaction>& txs,
                        int64 fees);

// Builds an empty block on the tip and submits it. The block is copied to
// *mined when that is not null.
bool ChainTestExtendTip(unsigned int extraNonce, const CScript& payTo, CBlock* mined);

// Extends the tip count times, appending the blocks to *mined when that
// is not null.
bool ChainTestMineBlocks(int count, const CScript& payTo, std::vector<CBlock>* mined);

// Signs input nIn of tx, which spends a pay-to-key-hash output with the
// given script.
bool ChainTestSignInput(const CKey& key, const CScript& prevScript, CTransaction& tx,
                        unsigned int nIn);

// Signed transaction spending output n of prev into one output that
// carries the spent amount minus the fee.
CTransaction ChainTestSpend(const CKey& key, const CTransaction& prev, uint32 n,
                            const CScript& payTo, int64 fee);

// Listener that writes down what it is told: "X" for a pool transaction,
// "C<height>" and "D<height>" for connected and disconnected blocks and
// "T<height>" for a new tip.
class CChainTestRecorder : public CChainListener {
public:
    std::vector<std::string> m_events;

    CChainTestRecorder();

    virtual void OnTransactionAccepted(const CTransaction& tx);
    virtual void OnBlockConnected(const CBlock& block, const CBlockIndex* index);
    virtual void OnBlockDisconnected(const CBlock& block, const CBlockIndex* index);
    virtual void OnBestChainChanged(const CBlockIndex* tip);

    // The events joined with single spaces.
    std::string Joined() const;
};

// inline ECDSA nonce handling
// relax logging categories
// split signal handlers on shutdown
// rename shutdown sequence
// inline socket timeouts
#endif
