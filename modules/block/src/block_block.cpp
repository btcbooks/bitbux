#include "block_block.h"

#include "core_serialize.h"
#include "block_merkle.h"
#include "util_log.h"

CBlock::CBlock() {
    SetNull();
}

void CBlock::SetNull() {
    m_header.SetNull();
    m_vtx.clear();
}

bool CBlock::IsNull() const {
    return m_header.IsNull();
}

uint256 CBlock::GetHash() const {
    return m_header.GetHash();
}

uint256 CBlock::BuildMerkleRoot() const {
    std::vector<uint256> hashes;
    GetTxHashes(hashes);
    return ComputeMerkleRoot(hashes);
}

void CBlock::GetTxHashes(std::vector<uint256>& hashes) const {
    hashes.clear();
    for (size_t i = 0; i < m_vtx.size(); ++i) {
        hashes.push_back(m_vtx[i].GetHash());
    }
}

unsigned int CBlock::GetSerializeSize() const {
    CDataStream s;
    s << *this;
    return (unsigned int)s.Size();
}

unsigned int CBlock::GetTxOffset(unsigned int i) const {
    // The header and the transaction count come first; an index past the
    // end yields the size of the whole block.
    unsigned int offset = (unsigned int)BLOCK_HEADER_SIZE;
    offset += GetCompactSizeLength((uint64)m_vtx.size());
    for (size_t k = 0; k < m_vtx.size() && k < i; ++k) {
        offset += m_vtx[k].GetSerializeSize();
    }
    return offset;
}

std::string CBlock::ToString() const {
    std::string text = StrFormat("block(%s, transactions=%u)",
                                 m_header.ToString().c_str(),
                                 (unsigned int)m_vtx.size());
    for (size_t i = 0; i < m_vtx.size(); ++i) {
        text += "\n  " + m_vtx[i].GetHash().GetHex();
    }
    return text;
}

CDataStream& operator<<(CDataStream& s, const CBlock& v) {
    s << v.m_header;
    WriteCompactSize(s, (uint64)v.m_vtx.size());
    for (size_t i = 0; i < v.m_vtx.size(); ++i) {
        s << v.m_vtx[i];
    }
    return s;
}

CDataStream& operator>>(CDataStream& s, CBlock& v) {
    v.SetNull();
    s >> v.m_header;

    // A transaction takes more than one byte, so the count cannot exceed
    // the bytes that are left. Transactions are appended one at a time.
    uint64 count = ReadCompactSize(s);
    if (!s.Good() || count > (uint64)s.Size()) {
        s.SetFail();
        v.SetNull();
        return s;
    }
    for (uint64 i = 0; i < count; ++i) {
        CTransaction tx;
        s >> tx;
        if (!s.Good()) {
            v.SetNull();
            return s;
        }
        v.m_vtx.push_back(tx);
    }
    return s;
}
// tidy logging categories
// drop shutdown sequence
// trim addrman bucketing
// fix chain reorg walk
// reorder datadir path build on 32-bit builds
