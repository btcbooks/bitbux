#include "rpc_methods_wallet.h"

#include <string>
#include <utility>
#include <vector>

#include "core_amount.h"
#include "core_chain_params.h"
#include "core_types.h"
#include "core_uint256.h"
#include "encoding_address.h"
#include "util_log.h"
#include "util_sync.h"
#include "crypto_key.h"
#include "crypto_pubkey.h"
#include "chain_state.h"
#include "wallet_wallet.h"
#include "rpc_errors.h"

namespace {

// Overwrites a secret before its buffer is released.
void WipeBytes(ByteVec& bytes)
{
    for (size_t i = 0; i < bytes.size(); ++i) {
        bytes[i] = 0;
    }
    bytes.clear();
}

bool ParseAddressArgument(const std::string& text, uint160& keyId, CRpcResponse& response)
{
    if (!DecodeAddress(text, Params().m_addressVersion, keyId)) {
        response.SetError(RPC_ERR_BAD_ARGUMENTS, "not a valid address of this network");
        return false;
    }
    return true;
}

// Reports a purse result code; true when the operation succeeded.
bool CheckWalletCode(int code, const std::string& detail, CRpcResponse& response)
{
    if (code == WALLET_OK) {
        return true;
    }
    int rpcCode = RpcErrorFromWallet(code);
    response.SetError(rpcCode, detail.empty() ? std::string(RpcErrorName(rpcCode)) : detail);
    return false;
}

std::string AddressOf(const uint160& keyId)
{
    return EncodeAddress(keyId, Params().m_addressVersion);
}

}

CWallet* RpcRequireWallet(CRpcResponse& response)
{
    CWallet* wallet = GetWallet();
    if (wallet == NULL) {
        response.SetError(RPC_ERR_PURSE, "purse not loaded");
    }
    return wallet;
}

void RpcGetNewAddress(const CRpcRequest& request, CRpcResponse& response)
{
    CWallet* wallet = RpcRequireWallet(response);
    if (wallet == NULL) {
        return;
    }
    std::string label;
    if (!request.m_args.empty()) {
        label = request.m_args[0];
    }
    CPubKey pubkey;
    if (!wallet->GetNewKey(label, pubkey)) {
        if (wallet->IsLocked()) {
            response.SetError(RPC_ERR_PURSE_LOCKED, "unlock the purse to create keys");
        } else {
            response.SetError(RPC_ERR_PURSE, "the purse could not store a new key");
        }
        return;
    }
    response.AddLine(AddressOf(pubkey.GetId()));
}

void RpcListAddresses(const CRpcRequest& request, CRpcResponse& response)
{
    (void)request;
    CWallet* wallet = RpcRequireWallet(response);
    if (wallet == NULL) {
        return;
    }
    std::vector<std::pair<uint160, std::string> > addresses;
    wallet->ListAddresses(addresses);
    for (size_t i = 0; i < addresses.size(); ++i) {
        std::string line = AddressOf(addresses[i].first);
        if (!addresses[i].second.empty()) {
            line += " " + addresses[i].second;
        }
        response.AddLine(line);
    }
}

void RpcSetLabel(const CRpcRequest& request, CRpcResponse& response)
{
    CWallet* wallet = RpcRequireWallet(response);
    if (wallet == NULL) {
        return;
    }
    uint160 keyId;
    if (!ParseAddressArgument(request.m_args[0], keyId, response)) {
        return;
    }
    if (!wallet->HaveKey(keyId)) {
        response.SetError(RPC_ERR_NOT_FOUND, "the purse does not own that address");
        return;
    }
    if (!wallet->SetLabel(keyId, request.m_args[1])) {
        response.SetError(RPC_ERR_PURSE, "the purse could not store the label");
        return;
    }
    response.AddLine("label set");
}

void RpcValidateAddress(const CRpcRequest& request, CRpcResponse& response)
{
    uint160 keyId;
    if (!DecodeAddress(request.m_args[0], Params().m_addressVersion, keyId)) {
        response.AddPairInt("valid", 0);
        return;
    }
    bool mine = false;
    std::string label;
    bool hasLabel = false;
    CWallet* wallet = GetWallet();
    if (wallet != NULL) {
        mine = wallet->HaveKey(keyId);
        hasLabel = wallet->GetLabel(keyId, label);
    }
    response.AddPairInt("valid", 1);
    response.AddPair("address", AddressOf(keyId));
    response.AddPairInt("mine", mine ? 1 : 0);
    if (hasLabel) {
        response.AddPair("label", label);
    }
}

void RpcGetBalance(const CRpcRequest& request, CRpcResponse& response)
{
    (void)request;
    CScopedLock lock(g_chainLock);
    CWallet* wallet = RpcRequireWallet(response);
    if (wallet == NULL) {
        return;
    }
    response.AddLine(FormatMoney(wallet->GetBalance()));
}

void RpcGetUnconfirmedBalance(const CRpcRequest& request, CRpcResponse& response)
{
    (void)request;
    CScopedLock lock(g_chainLock);
    CWallet* wallet = RpcRequireWallet(response);
    if (wallet == NULL) {
        return;
    }
    response.AddLine(FormatMoney(wallet->GetUnconfirmedBalance()));
}

void RpcSend(const CRpcRequest& request, CRpcResponse& response)
{
    uint160 dest;
    if (!ParseAddressArgument(request.m_args[0], dest, response)) {
        return;
    }
    int64 amount = 0;
    if (!ParseMoney(request.m_args[1], &amount) || amount <= 0) {
        response.SetError(RPC_ERR_BAD_ARGUMENTS, "amount must be a positive number of bux");
        return;
    }

    // The payment enters the memory pool, so the chain lock comes before
    // the lock of the purse.
    CScopedLock lock(g_chainLock);
    CWallet* wallet = RpcRequireWallet(response);
    if (wallet == NULL) {
        return;
    }
    uint256 txid;
    std::string detail;
    int code = wallet->SendMoney(dest, amount, &txid, &detail);
    if (!CheckWalletCode(code, detail, response)) {
        return;
    }
    LogPrintf("rpc: sent %s bux in transaction %s", FormatMoney(amount).c_str(),
              txid.GetHex().c_str());
    response.AddLine(txid.GetHex());
}

void RpcListTransactions(const CRpcRequest& request, CRpcResponse& response)
{
    long long count = RPC_LIST_TX_DEFAULT;
    if (!request.m_args.empty()) {
        if (!RpcParseInt(request.m_args[0], &count) || count < 1 ||
            count > (long long)RPC_LIST_TX_MAX) {
            response.SetError(RPC_ERR_BAD_ARGUMENTS,
                              StrFormat("count must be between 1 and %u", RPC_LIST_TX_MAX));
            return;
        }
    }

    std::vector<CWalletTxInfo> infos;
    {
        CScopedLock lock(g_chainLock);
        CWallet* wallet = RpcRequireWallet(response);
        if (wallet == NULL) {
            return;
        }
        wallet->ListTransactions(infos, (unsigned int)count);
    }
    for (size_t i = 0; i < infos.size(); ++i) {
        const CWalletTxInfo& info = infos[i];
        std::string line = info.m_hash.GetHex();
        line += StrFormat(" height=%d time=%lld", info.m_height, (long long)info.m_time);
        line += " credit=" + FormatMoney(info.m_credit);
        line += " debit=" + FormatMoney(info.m_debit);
        line += " fee=" + FormatMoney(info.m_fee);
        line += StrFormat(" coinbase=%d", info.m_coinbase ? 1 : 0);
        response.AddLine(line);
    }
}

void RpcSetTxFee(const CRpcRequest& request, CRpcResponse& response)
{
    CWallet* wallet = RpcRequireWallet(response);
    if (wallet == NULL) {
        return;
    }
    int64 fee = 0;
    if (!ParseMoney(request.m_args[0], &fee)) {
        response.SetError(RPC_ERR_BAD_ARGUMENTS, "fee must be a number of bux");
        return;
    }
    wallet->SetFeePerKb(fee);
    response.AddLine(FormatMoney(wallet->GetFeePerKb()));
}

void RpcDumpKey(const CRpcRequest& request, CRpcResponse& response)
{
    CWallet* wallet = RpcRequireWallet(response);
    if (wallet == NULL) {
        return;
    }
    uint160 keyId;
    if (!ParseAddressArgument(request.m_args[0], keyId, response)) {
        return;
    }
    if (!wallet->HaveKey(keyId)) {
        response.SetError(RPC_ERR_NOT_FOUND, "the purse does not own that address");
        return;
    }
    if (wallet->IsLocked()) {
        response.SetError(RPC_ERR_PURSE_LOCKED, "unlock the purse to read secrets");
        return;
    }
    ByteVec secret;
    if (!wallet->ExportSecret(keyId, secret)) {
        WipeBytes(secret);
        response.SetError(RPC_ERR_PURSE, "the secret could not be read");
        return;
    }
    response.AddLine(EncodeSecret(secret, Params().m_secretVersion));
    WipeBytes(secret);
}

void RpcImportKey(const CRpcRequest& request, CRpcResponse& response)
{
    ByteVec secret;
    if (!DecodeSecret(request.m_args[0], Params().m_secretVersion, secret)) {
        WipeBytes(secret);
        response.SetError(RPC_ERR_BAD_ARGUMENTS, "not a valid secret of this network");
        return;
    }
    CKey key;
    if (!key.SetSecret(secret)) {
        WipeBytes(secret);
        response.SetError(RPC_ERR_BAD_ARGUMENTS, "the secret is not a usable key");
        return;
    }
    uint160 keyId = key.GetPubKey().GetId();
    std::string label;
    if (request.m_args.size() > 1) {
        label = request.m_args[1];
    }

    CScopedLock lock(g_chainLock);
    CWallet* wallet = RpcRequireWallet(response);
    if (wallet == NULL) {
        WipeBytes(secret);
        return;
    }
    if (wallet->IsLocked()) {
        WipeBytes(secret);
        response.SetError(RPC_ERR_PURSE_LOCKED, "unlock the purse to add keys");
        return;
    }
    bool stored = wallet->ImportSecret(secret, label);
    WipeBytes(secret);
    if (!stored) {
        response.SetError(RPC_ERR_PURSE, "the purse could not store the key");
        return;
    }
    response.AddLine(AddressOf(keyId));
}

void RpcEncryptPurse(const CRpcRequest& request, CRpcResponse& response)
{
    CWallet* wallet = RpcRequireWallet(response);
    if (wallet == NULL) {
        return;
    }
    if (wallet->IsCrypted()) {
        response.SetError(RPC_ERR_PURSE, "the purse is already encrypted");
        return;
    }
    if (!CheckWalletCode(wallet->EncryptPurse(request.m_args[0]), "", response)) {
        return;
    }
    LogPrintf("rpc: purse encrypted");
    response.AddLine("purse encrypted");
}

void RpcUnlock(const CRpcRequest& request, CRpcResponse& response)
{
    CWallet* wallet = RpcRequireWallet(response);
    if (wallet == NULL) {
        return;
    }
    long long seconds = 0;
    if (!RpcParseInt(request.m_args[1], &seconds) || seconds < 0 ||
        seconds > RPC_UNLOCK_MAX_SECONDS) {
        response.SetError(RPC_ERR_BAD_ARGUMENTS, "seconds must be a number from 0 to one year");
        return;
    }
    if (!wallet->IsCrypted()) {
        response.SetError(RPC_ERR_PURSE, "the purse is not encrypted");
        return;
    }
    if (!CheckWalletCode(wallet->UnlockPurse(request.m_args[0], (int)seconds), "", response)) {
        return;
    }
    response.AddLine("purse unlocked");
}

void RpcLock(const CRpcRequest& request, CRpcResponse& response)
{
    (void)request;
    CWallet* wallet = RpcRequireWallet(response);
    if (wallet == NULL) {
        return;
    }
    if (!wallet->IsCrypted()) {
        response.SetError(RPC_ERR_PURSE, "the purse is not encrypted");
        return;
    }
    wallet->LockPurse();
    response.AddLine("purse locked");
}

void RpcChangePass(const CRpcRequest& request, CRpcResponse& response)
{
    CWallet* wallet = RpcRequireWallet(response);
    if (wallet == NULL) {
        return;
    }
    if (!wallet->IsCrypted()) {
        response.SetError(RPC_ERR_PURSE, "the purse is not encrypted");
        return;
    }
    int code = wallet->ChangePassphrase(request.m_args[0], request.m_args[1]);
    if (!CheckWalletCode(code, "", response)) {
        return;
    }
    LogPrintf("rpc: purse passphrase changed");
    response.AddLine("passphrase changed");
}

void RpcBackupPurse(const CRpcRequest& request, CRpcResponse& response)
{
    CWallet* wallet = RpcRequireWallet(response);
    if (wallet == NULL) {
        return;
    }
    std::string detail;
    if (!wallet->Backup(request.m_args[0], &detail)) {
        response.SetError(RPC_ERR_PURSE, detail.empty() ? "backup failed" : detail);
        return;
    }
    response.AddLine("purse copied to " + request.m_args[0]);
}
// rename compact block fill
// clarify peer handshake validation
// rework amount formatting
// harden checkqueue batching
// optimize lock ordering in net
// fix socket timeouts on shutdown
// tidy script interpreter stack
// rename script cache in the RPC path
