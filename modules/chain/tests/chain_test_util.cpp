#include "chain_test_util.h"

#include "harness.h"

#include "core_amount.h"
#include "core_chain_params.h"
#include "core_limits.h"
#include "util_log.h"
#include "util_path.h"
#include "util_time.h"
#include "script_standard.h"
#include "tx_sign.h"
#include "block_store.h"
#include "pow_template.h"
#include "db_env.h"
#include "chain_accept.h"
#include "chain_mempool.h"
#include "chain_state.h"

std::string ChainTestOpenLedger(const char* tag) {
    SelectParams(NETWORK_REGNET);
    SetMockTime((long long)Params().m_genesisTime + CHAIN_TEST_CLOCK_LEAD);

    std::string dir = TestTempDir(tag);
    SetDataDir(dir);
    ResetBlockStore();

    std::string error;
    if (GetDbEnv().Open(dir)) {
        InitChain(&error);
    }
    return dir;
}

void ChainTestCloseLedger(const std::string& dir) {
    ShutdownChain();
    GetDbEnv().Close();
    ResetBlockStore();
    SetMockTime(0);
    SelectParams(NETWORK_MAIN);
    TestRemoveDir(dir);
}

CScript ChainTestKeyScript(const CKey& key) {
    return MakePayToKeyHash(key.GetPubKey().GetId());
}

CTransaction ChainTestCoinbase(int height, unsigned int extraNonce, int64 value,
                               const CScript& payTo) {
    CTransaction tx;
    tx.m_version = TX_CURRENT_VERSION;
    tx.m_lockTime = 0;

    CTxIn in;
    in.m_prevout.SetNull();
    CScript sig;
    sig.PushInt((int64)height).PushInt((int64)extraNonce);
    in.m_scriptSig = sig;
    in.m_sequence = SEQUENCE_FINAL;
    tx.m_vin.push_back(in);

    tx.m_vout.push_back(CTxOut(value, payTo));
    return tx;
}

uint32 ChainTestNextTime(const CBlockIndex* parent) {
    int64 earliest = parent->GetMedianTimePast() + 1;
    int64 now = (int64)GetAdjustedTime();
    return (uint32)(earliest > now ? earliest : now);
}

bool ChainTestFindNonce(CBlock& block, bool wantValid) {
    CPowTemplate tpl;
    if (!tpl.Assign(block.m_header)) {
        return false;
    }
    if (wantValid) {
        uint32 nonce = 0;
        uint256 hash;
        if (!tpl.Scan(0, CHAIN_TEST_MAX_NONCE, &nonce, &hash)) {
            return false;
        }
        block.m_header.m_nonce = nonce;
        return true;
    }
    for (uint32 nonce = 0; nonce < CHAIN_TEST_MAX_NONCE; ++nonce) {
        if (tpl.HashWithNonce(nonce) > tpl.Target()) {
            block.m_header.m_nonce = nonce;
            return true;
        }
    }
    return false;
}

CBlock ChainTestBlockAt(const uint256& prevHash, int height, uint32 time,
                        unsigned int extraNonce, int64 coinbaseValue,
                        const CScript& payTo, const std::vector<CTransaction>& txs) {
    CBlock block;
    block.m_header.m_version = BLOCK_CURRENT_VERSION;
    block.m_header.m_hashPrev = prevHash;
    block.m_header.m_time = time;
    // The regression network never retargets.
    block.m_header.m_bits = Params().m_powLimitBits;
    block.m_header.m_nonce = 0;

    block.m_vtx.push_back(ChainTestCoinbase(height, extraNonce, coinbaseValue, payTo));
    for (size_t i = 0; i < txs.size(); ++i) {
        block.m_vtx.push_back(txs[i]);
    }
    block.m_header.m_merkleRoot = block.BuildMerkleRoot();
    ChainTestFindNonce(block, true);
    return block;
}

CBlock ChainTestBlockOn(const CBlockIndex* parent, unsigned int extraNonce,
                        const CScript& payTo, const std::vector<CTransaction>& txs,
                        int64 fees) {
    int height = parent->m_height + 1;
    CBlock block = ChainTestBlockAt(parent->m_hash, height, ChainTestNextTime(parent),
                                    extraNonce, GetBlockSubsidy(height, Params()) + fees,
                                    payTo, txs);
    // Follow the rule of the chain for the work target, whatever it is.
    uint32 bits = GetNextWorkRequired(parent, Params());
    if (block.m_header.m_bits != bits) {
        block.m_header.m_bits = bits;
        ChainTestFindNonce(block, true);
    }
    return block;
}

bool ChainTestExtendTip(unsigned int extraNonce, const CScript& payTo, CBlock* mined) {
    const CBlockIndex* tip = ChainTip();
    if (tip == NULL) {
        return false;
    }
    std::vector<CTransaction> none;
    CBlock block = ChainTestBlockOn(tip, extraNonce, payTo, none, 0);
    if (mined != NULL) {
        *mined = block;
    }
    int result = BLOCK_RESULT_ERROR;
    std::string reason;
    return ProcessBlock(block, &result, &reason);
}

bool ChainTestMineBlocks(int count, const CScript& payTo, std::vector<CBlock>* mined) {
    for (int i = 0; i < count; ++i) {
        CBlock block;
        if (!ChainTestExtendTip(0, payTo, &block)) {
            return false;
        }
        if (mined != NULL) {
            mined->push_back(block);
        }
    }
    return true;
}

bool ChainTestSignInput(const CKey& key, const CScript& prevScript, CTransaction& tx,
                        unsigned int nIn) {
    if (nIn >= tx.m_vin.size()) {
        return false;
    }
    uint256 digest = SignatureHash(prevScript, tx, nIn, SIGHASH_ALL);
    ByteVec sig;
    if (!key.Sign(digest, sig)) {
        return false;
    }
    sig.push_back((unsigned char)SIGHASH_ALL);

    CScript scriptSig;
    scriptSig.PushData(sig).PushData(key.GetPubKey().Raw());
    tx.m_vin[nIn].m_scriptSig = scriptSig;
    return true;
}

CTransaction ChainTestSpend(const CKey& key, const CTransaction& prev, uint32 n,
                            const CScript& payTo, int64 fee) {
    CTransaction tx;
    tx.m_version = TX_CURRENT_VERSION;
    tx.m_lockTime = 0;
    tx.m_vin.push_back(CTxIn(COutPoint(prev.GetHash(), n), CScript(), SEQUENCE_FINAL));
    tx.m_vout.push_back(CTxOut(prev.m_vout[n].m_value - fee, payTo));
    ChainTestSignInput(key, prev.m_vout[n].m_scriptPubKey, tx, 0);
    return tx;
}

CChainTestRecorder::CChainTestRecorder() : m_events() { }

void CChainTestRecorder::OnTransactionAccepted(const CTransaction&) {
    m_events.push_back("X");
}

void CChainTestRecorder::OnBlockConnected(const CBlock&, const CBlockIndex* index) {
    m_events.push_back(StrFormat("C%d", index->m_height));
}

void CChainTestRecorder::OnBlockDisconnected(const CBlock&, const CBlockIndex* index) {
    m_events.push_back(StrFormat("D%d", index->m_height));
}

void CChainTestRecorder::OnBestChainChanged(const CBlockIndex* tip) {
    m_events.push_back(StrFormat("T%d", tip->m_height));
}

std::string CChainTestRecorder::Joined() const {
    std::string joined;
    for (size_t i = 0; i < m_events.size(); ++i) {
        if (i != 0) {
            joined += " ";
        }
        joined += m_events[i];
    }
    return joined;
}
// rename tx relay filter during reindex
// relax key pool refill
// simplify version message parse
