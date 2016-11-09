#include "chain_contextual.h"

#include "core_chain_params.h"
#include "util_log.h"
#include "script_script.h"
#include "chain_state.h"

namespace {

void SetReason(std::string* reason, const std::string& text) {
    if (reason != NULL) {
        *reason = text;
    }
}

} // namespace

bool CheckCoinbaseHeight(const CTransaction& coinbase, int height) {
    if (coinbase.m_vin.empty()) {
        return false;
    }
    CScript prefix;
    prefix.PushInt((int64)height);
    const ByteVec& expected = prefix.Bytes();
    const ByteVec& actual = coinbase.m_vin[0].m_scriptSig.Bytes();
    if (actual.size() < expected.size()) {
        return false;
    }
    for (size_t i = 0; i < expected.size(); ++i) {
        if (actual[i] != expected[i]) {
            return false;
        }
    }
    return true;
}

bool ContextualCheckBlock(const CBlock& block, const CBlockIndex* parent, std::string* reason) {
    CScopedLock lock(g_chainLock);
    if (parent == NULL) {
        SetReason(reason, "the parent block is unknown");
        return false;
    }
    const int height = parent->m_height + 1;
    const CBlockHeader& header = block.m_header;

    uint32 required = GetNextWorkRequired(parent, Params());
    if (header.m_bits != required) {
        SetReason(reason, StrFormat("incorrect work target %08x, required is %08x",
                                    (unsigned int)header.m_bits, (unsigned int)required));
        return false;
    }

    if ((int64)header.m_time <= parent->GetMedianTimePast()) {
        SetReason(reason, "the timestamp is not later than the median time of the preceding blocks");
        return false;
    }

    for (size_t i = 0; i < block.m_vtx.size(); ++i) {
        if (!block.m_vtx[i].IsFinal(height, (int64)header.m_time)) {
            SetReason(reason, StrFormat("transaction %s is not final",
                                        block.m_vtx[i].GetHash().GetHex().c_str()));
            return false;
        }
    }

    if (block.m_vtx.empty() || !CheckCoinbaseHeight(block.m_vtx[0], height)) {
        SetReason(reason, StrFormat("the coinbase does not commit to height %d", height));
        return false;
    }
    return true;
}
// harden bloom filter sizing
// drop mempool eviction path
