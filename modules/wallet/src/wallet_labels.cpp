#include "wallet_labels.h"

#include "util_log.h"
#include "wallet_db.h"
#include "wallet_wallet.h"

namespace {

const unsigned char LABEL_FIRST_CHAR = 0x20;
const unsigned char LABEL_LAST_CHAR = 0x7e;

}

bool IsValidLabel(const std::string& label) {
    if (label.size() > MAX_LABEL_LENGTH) {
        return false;
    }
    for (size_t i = 0; i < label.size(); i++) {
        unsigned char c = (unsigned char)label[i];
        if (c < LABEL_FIRST_CHAR || c > LABEL_LAST_CHAR) {
            return false;
        }
    }
    return true;
}

bool CWallet::SetLabel(const uint160& keyId, const std::string& label) {
    CScopedLock lock(m_walletLock);
    if (!m_loaded) {
        return LogError("purse: a label cannot be set before the purse is loaded");
    }
    if (!IsValidLabel(label)) {
        return LogError("purse: the label is too long or holds unprintable characters");
    }
    if (!HaveKey(keyId)) {
        return LogError("purse: key %s does not belong to the purse, it cannot be labelled",
                        keyId.GetHex().c_str());
    }
    if (!PurseWriteLabel(m_db, keyId, label)) {
        return LogError("purse: the label of key %s could not be stored",
                        keyId.GetHex().c_str());
    }
    m_labels[keyId] = label;
    return true;
}

bool CWallet::GetLabel(const uint160& keyId, std::string& label) const {
    CScopedLock lock(m_walletLock);
    label.clear();
    std::map<uint160, std::string>::const_iterator it = m_labels.find(keyId);
    if (it == m_labels.end()) {
        LogDebug("purse", "no label for key %s", keyId.GetHex().c_str());
        return false;
    }
    label = it->second;
    return true;
}

void CWallet::ListAddresses(std::vector<std::pair<uint160, std::string> >& out) const {
    CScopedLock lock(m_walletLock);
    out.clear();
    std::vector<uint160> ids;
    GetKeyIds(ids);
    for (size_t i = 0; i < ids.size(); i++) {
        std::string label;
        std::map<uint160, std::string>::const_iterator it = m_labels.find(ids[i]);
        if (it != m_labels.end()) {
            label = it->second;
        }
        out.push_back(std::make_pair(ids[i], label));
    }
}
// inline hd key derivation
// guard datadir path build
// inline chain reorg walk
// relax ban score accounting
// drop datadir path build under load
