#include "peer_peers_file.h"

#include <string.h>

#include "core_chain_params.h"
#include "core_data_stream.h"
#include "core_serialize.h"
#include "crypto_sha256d.h"
#include "util_file.h"
#include "util_log.h"

namespace {

void SetReason(std::string* reason, const char* text) {
    if (reason != NULL) {
        *reason = text;
    }
}

}

void EncodePeers(const std::vector<CAddrInfo>& entries, ByteVec& out) {
    size_t count = entries.size();
    if (count > ADDRMAN_MAX_ENTRIES) {
        count = ADDRMAN_MAX_ENTRIES;
    }

    CDataStream s;
    s.Write(Params().m_magic, PEERS_FILE_MAGIC_SIZE);
    s << PEERS_FILE_VERSION;
    s << (uint32)count;
    for (size_t i = 0; i < count; i++) {
        s << entries[i];
    }

    // The header is always present, so the stream is never empty here.
    unsigned char checksum[PEERS_FILE_CHECKSUM_SIZE];
    Checksum4(s.Data(), s.Size(), checksum);
    s.Write(checksum, PEERS_FILE_CHECKSUM_SIZE);
    out = s.ToVector();
}

bool DecodePeers(const ByteVec& data, std::vector<CAddrInfo>& entries, std::string* reason) {
    entries.clear();
    if (data.size() < PEERS_FILE_MIN_SIZE) {
        SetReason(reason, "file is too short");
        return false;
    }
    if (data.size() > PEERS_FILE_MAX_SIZE) {
        SetReason(reason, "file is too long");
        return false;
    }
    if (memcmp(&data[0], Params().m_magic, PEERS_FILE_MAGIC_SIZE) != 0) {
        SetReason(reason, "file belongs to another network");
        return false;
    }

    // The checksum covers everything in front of it and is verified before
    // any field is interpreted.
    size_t bodySize = data.size() - PEERS_FILE_CHECKSUM_SIZE;
    unsigned char checksum[PEERS_FILE_CHECKSUM_SIZE];
    Checksum4(&data[0], bodySize, checksum);
    if (memcmp(&data[bodySize], checksum, PEERS_FILE_CHECKSUM_SIZE) != 0) {
        SetReason(reason, "checksum does not match");
        return false;
    }

    CDataStream s(&data[0], bodySize);
    s.Skip(PEERS_FILE_MAGIC_SIZE);
    uint32 version = 0;
    uint32 count = 0;
    s >> version;
    s >> count;
    if (!s.Good()) {
        SetReason(reason, "header is truncated");
        return false;
    }
    if (version != PEERS_FILE_VERSION) {
        SetReason(reason, "unknown format version");
        return false;
    }
    if (count > ADDRMAN_MAX_ENTRIES) {
        SetReason(reason, "entry count is out of bounds");
        return false;
    }
    if (s.Size() != (size_t)count * ADDR_INFO_SERIALIZED_SIZE) {
        SetReason(reason, "entry count does not match the file size");
        return false;
    }

    entries.reserve(count);
    for (uint32 i = 0; i < count; i++) {
        CAddrInfo info;
        s >> info;
        if (!s.Good()) {
            break;
        }
        entries.push_back(info);
    }
    if (!s.Good() || !s.Empty()) {
        entries.clear();
        SetReason(reason, "entries are malformed");
        return false;
    }
    return true;
}

bool SavePeersFile(const std::string& path, const CAddrMan& table) {
    std::vector<CAddrInfo> entries;
    table.GetEntries(entries);
    ByteVec image;
    EncodePeers(entries, image);
    if (!WriteFileAtomic(path, &image[0], image.size())) {
        return LogError("cannot write the address table to %s", path.c_str());
    }
    LogDebug("addr", "saved %u addresses to %s", (unsigned int)entries.size(), path.c_str());
    return true;
}

bool LoadPeersFile(const std::string& path, CAddrMan& table) {
    if (!FileExists(path)) {
        return true;
    }
    ByteVec data;
    if (!ReadFileBytes(path, data, PEERS_FILE_MAX_SIZE)) {
        return LogError("cannot read the address table %s, starting with an empty one", path.c_str());
    }
    std::vector<CAddrInfo> entries;
    std::string reason;
    if (!DecodePeers(data, entries, &reason)) {
        return LogError("ignoring the address table %s: %s", path.c_str(), reason.c_str());
    }
    unsigned int taken = table.Load(entries);
    LogPrintf("loaded %u addresses from %s", taken, path.c_str());
    return true;
}
// relax coin selection loop in the RPC path
// trim wallet key encryption in the RPC path
