// Copyright (c) 2026 The Korsh Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <audit_anchor.h>
#include <crypto/pq/pq_mldsa65.h>
#include <rpc/server.h>
#include <rpc/util.h>
#include <support/cleanse.h>
#include <univalue.h>
#include <util/strencodings.h>
#include <util/system.h>
#include <util/time.h>
#include <wallet/coincontrol.h>
#include <wallet/rpc/util.h>
#include <wallet/spend.h>
#include <wallet/wallet.h>

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#ifndef WIN32
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace wallet {

namespace {

std::string SanitizeWalletFileTag(const std::string& name)
{
    std::string tag;
    tag.reserve(name.size());
    for (unsigned char c : name) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-') {
            tag.push_back(static_cast<char>(c));
        } else {
            tag.push_back('_');
        }
    }
    return tag.empty() ? "default" : tag;
}

fs::path GetPQKeystorePath(const CWallet& wallet)
{
    const std::string tag = SanitizeWalletFileTag(wallet.GetName());
    return gArgs.GetDataDirNet() / fs::PathFromString("pq_keys_" + tag + ".json");
}

UniValue LoadPQKeystore(const fs::path& path)
{
    UniValue root(UniValue::VOBJ);
    std::ifstream ifs(path);
    if (!ifs.is_open()) {
        return root;
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    const std::string content = ss.str();
    if (content.empty()) {
        return root;
    }
    UniValue parsed;
    if (!parsed.read(content) || !parsed.isObject()) {
        throw JSONRPCError(RPC_WALLET_ERROR, "Corrupted PQ keystore JSON file");
    }
    return parsed;
}

void SavePQKeystore(const fs::path& path, const UniValue& root)
{
    const fs::path tmp = fs::PathFromString(fs::PathToString(path) + ".tmp");
    std::string serialized = root.write(2) + "\n";
#ifndef WIN32
    {
        const int fd = ::open(fs::PathToString(tmp).c_str(), O_WRONLY | O_CREAT | O_TRUNC, S_IRUSR | S_IWUSR);
        if (fd < 0) {
            memory_cleanse(serialized.data(), serialized.size());
            throw JSONRPCError(RPC_WALLET_ERROR, "Failed to open PQ keystore for writing");
        }
        size_t written = 0;
        while (written < serialized.size()) {
            const ssize_t n = ::write(fd, serialized.data() + written, serialized.size() - written);
            if (n <= 0) {
                ::close(fd);
                memory_cleanse(serialized.data(), serialized.size());
                throw JSONRPCError(RPC_WALLET_ERROR, "Failed to flush PQ keystore to disk");
            }
            written += static_cast<size_t>(n);
        }
        if (::fsync(fd) != 0) {
            ::close(fd);
            memory_cleanse(serialized.data(), serialized.size());
            throw JSONRPCError(RPC_WALLET_ERROR, "Failed to fsync PQ keystore to disk");
        }
        ::close(fd);
    }
#else
    {
        std::ofstream ofs(tmp, std::ios::out | std::ios::trunc);
        if (!ofs.is_open()) {
            memory_cleanse(serialized.data(), serialized.size());
            throw JSONRPCError(RPC_WALLET_ERROR, "Failed to open PQ keystore for writing");
        }
        ofs << serialized;
        ofs.flush();
        if (!ofs.good()) {
            memory_cleanse(serialized.data(), serialized.size());
            throw JSONRPCError(RPC_WALLET_ERROR, "Failed to flush PQ keystore to disk");
        }
    }
#endif
    memory_cleanse(serialized.data(), serialized.size());
    std::error_code ec;
    fs::rename(tmp, path, ec);
    if (ec) {
        throw JSONRPCError(RPC_WALLET_ERROR, "Failed to atomically commit PQ keystore: " + ec.message());
    }
#ifndef WIN32
    chmod(fs::PathToString(path).c_str(), S_IRUSR | S_IWUSR);
#endif
}

UniValue BroadcastAuditAnchorTx(CWallet& wallet, const korsh::AuditAnchor& anchor)
{
    CScript anchor_script;
    std::vector<unsigned char> payload;
    std::string err;
    if (!korsh::BuildAuditAnchorPayload(anchor, payload, err) ||
        !korsh::BuildAuditAnchorScript(anchor, anchor_script, err)) {
        throw JSONRPCError(RPC_INVALID_PARAMETER, err);
    }

    if (wallet.IsWalletFlagSet(WALLET_FLAG_DISABLE_PRIVATE_KEYS)) {
        throw JSONRPCError(RPC_WALLET_ERROR, "Private keys are disabled for this wallet");
    }
    EnsureWalletIsUnlocked(wallet);

    std::vector<CRecipient> recipients;
    recipients.push_back({anchor_script, /*nAmount=*/0, /*fSubtractFeeFromAmount=*/false});

    CCoinControl coin_control;
    auto res = CreateTransaction(wallet, recipients, RANDOM_CHANGE_POSITION, coin_control, /*sign=*/true);
    if (!res) {
        throw JSONRPCError(RPC_WALLET_INSUFFICIENT_FUNDS, util::ErrorString(res).original);
    }

    const CTransactionRef& tx = res->tx;
    mapValue_t map_value;
    map_value["comment"] = "korsh_audit_anchor:" + korsh::AuditAnchorTypeToString(anchor.type);
    wallet.CommitTransaction(tx, std::move(map_value), {});

    UniValue out(UniValue::VOBJ);
    out.pushKV("txid", tx->GetHash().GetHex());
    out.pushKV("type", korsh::AuditAnchorTypeToString(anchor.type));
    out.pushKV("type_code", static_cast<int>(anchor.type));
    out.pushKV("hash", anchor.hash.GetHex());
    out.pushKV("sequence", static_cast<int64_t>(anchor.sequence));
    out.pushKV("payload_hex", HexStr(payload));
    out.pushKV("payload_bytes", static_cast<int>(payload.size()));
    return out;
}

} // namespace

RPCHelpMan createauditanchor()
{
    return RPCHelpMan{"createauditanchor",
        "\nCreate, sign, and broadcast a Korsh OP_RETURN v1 immutable audit anchor transaction directly on L1.\n"
        + HELP_REQUIRING_PASSPHRASE,
        {
            {"type", RPCArg::Type::STR, RPCArg::Optional::NO, "Anchor type: por (Proof of Reserves), oracle, state, or pqcommit."},
            {"hash", RPCArg::Type::STR_HEX, RPCArg::Optional::NO, "32-byte (64 hex chars) SHA-256 or Merkle root digest to anchor."},
            {"sequence", RPCArg::Type::NUM, RPCArg::Default{0}, "Optional monotonic uint32 sequence or epoch number."},
            {"metadata_hex", RPCArg::Type::STR_HEX, RPCArg::Default{""}, "Optional metadata bytes in hex (max 38 bytes)."},
        },
        RPCResult{
            RPCResult::Type::OBJ, "", "",
            {
                {RPCResult::Type::STR_HEX, "txid", "Broadcast transaction id"},
                {RPCResult::Type::STR, "type", "Anchor type name"},
                {RPCResult::Type::NUM, "type_code", "Numeric anchor type code"},
                {RPCResult::Type::STR_HEX, "hash", "Anchored 32-byte digest"},
                {RPCResult::Type::NUM, "sequence", "Sequence number"},
                {RPCResult::Type::STR_HEX, "payload_hex", "Canonical KSH1 OP_RETURN v1 payload hex"},
                {RPCResult::Type::NUM, "payload_bytes", "Payload size in bytes"},
            }
        },
        RPCExamples{
            HelpExampleCli("createauditanchor", "\"por\" \"8f3cefccdb075bb487f090e9811ac067d655f53c80c07b72ff6a08a3372bcd75\" 1")
        },
        [&](const RPCHelpMan& self, const JSONRPCRequest& request) -> UniValue
        {
            std::shared_ptr<CWallet> const pwallet = GetWalletForJSONRPCRequest(request);
            if (!pwallet) return NullUniValue;

            korsh::AuditAnchor anchor;
            if (!korsh::ParseAuditAnchorType(request.params[0].get_str(), anchor.type)) {
                throw JSONRPCError(RPC_INVALID_PARAMETER, "Invalid type. Expected: por, oracle, state, or pqcommit");
            }
            anchor.hash = ParseHashV(request.params[1], "hash");
            if (!request.params[2].isNull()) {
                const int64_t seq = request.params[2].getInt<int64_t>();
                if (seq < 0 || seq > 0xFFFFFFFFLL) {
                    throw JSONRPCError(RPC_INVALID_PARAMETER, "Sequence must be a uint32 (0..4294967295)");
                }
                anchor.sequence = static_cast<uint32_t>(seq);
            }
            if (!request.params[3].isNull() && !request.params[3].get_str().empty()) {
                anchor.metadata = ParseHexV(request.params[3], "metadata_hex");
            }

            LOCK(pwallet->cs_wallet);
            return BroadcastAuditAnchorTx(*pwallet, anchor);
        },
    };
}

RPCHelpMan getnewpqkey()
{
    return RPCHelpMan{"getnewpqkey",
        "\nGenerate a new opt-in NIST FIPS 204 ML-DSA-65 (Dilithium3) post-quantum keypair in the wallet.\n"
        + HELP_REQUIRING_PASSPHRASE,
        {
            {"label", RPCArg::Type::STR, RPCArg::Default{""}, "Optional human-readable label for this PQ identity."},
        },
        RPCResult{
            RPCResult::Type::OBJ, "", "",
            {
                {RPCResult::Type::STR, "pq_id", "Short identifier derived from the PQ public key commitment"},
                {RPCResult::Type::STR, "algorithm", "NIST FIPS 204 ML-DSA-65"},
                {RPCResult::Type::STR, "label", "Key label"},
                {RPCResult::Type::NUM, "pubkey_bytes", "Public key byte length (1952)"},
                {RPCResult::Type::STR_HEX, "commitment_sha256", "32-byte SHA-256 identity commitment for OP_RETURN v1 Type 0x04"},
                {RPCResult::Type::STR_HEX, "pubkey_hex", "Hex-encoded ML-DSA-65 public key"},
            }
        },
        RPCExamples{
            HelpExampleCli("getnewpqkey", "\"treasury-pq-1\"")
        },
        [&](const RPCHelpMan& self, const JSONRPCRequest& request) -> UniValue
        {
            std::shared_ptr<CWallet> const pwallet = GetWalletForJSONRPCRequest(request);
            if (!pwallet) return NullUniValue;

            LOCK(pwallet->cs_wallet);
            EnsureWalletIsUnlocked(*pwallet);

            const std::string label = request.params[0].isNull() ? "" : request.params[0].get_str();

            korsh::pq::MLDSA65KeyPair kp;
            if (!korsh::pq::GenerateKeyPair(kp)) {
                throw JSONRPCError(RPC_INTERNAL_ERROR, "ML-DSA-65 keypair generation failed");
            }

            const uint256 commitment = korsh::pq::ComputePublicKeyCommitment(kp.pubkey);
            const std::string pq_id = "pq1_" + commitment.GetHex().substr(0, 16);

            const fs::path ks_path = GetPQKeystorePath(*pwallet);
            UniValue ks = LoadPQKeystore(ks_path);

            std::string seckey_hex = HexStr(kp.seckey);
            UniValue rec(UniValue::VOBJ);
            rec.pushKV("algorithm", korsh::pq::MLDSA65_ALGORITHM_NAME);
            rec.pushKV("label", label);
            rec.pushKV("created_at", GetTime());
            rec.pushKV("commitment_sha256", commitment.GetHex());
            rec.pushKV("pubkey_hex", HexStr(kp.pubkey));
            rec.pushKV("seckey_hex", seckey_hex);
            ks.pushKV(pq_id, rec);

            try {
                SavePQKeystore(ks_path, ks);
            } catch (...) {
                memory_cleanse(seckey_hex.data(), seckey_hex.size());
                memory_cleanse(kp.seckey.data(), kp.seckey.size());
                throw;
            }
            memory_cleanse(seckey_hex.data(), seckey_hex.size());
            memory_cleanse(kp.seckey.data(), kp.seckey.size());

            UniValue res(UniValue::VOBJ);
            res.pushKV("pq_id", pq_id);
            res.pushKV("algorithm", korsh::pq::MLDSA65_ALGORITHM_NAME);
            res.pushKV("label", label);
            res.pushKV("pubkey_bytes", static_cast<int>(kp.pubkey.size()));
            res.pushKV("commitment_sha256", commitment.GetHex());
            res.pushKV("pubkey_hex", HexStr(kp.pubkey));
            return res;
        },
    };
}

RPCHelpMan listpqkeys()
{
    return RPCHelpMan{"listpqkeys",
        "\nList all opt-in ML-DSA-65 post-quantum public identities stored in this wallet (never exposes private keys).\n",
        {},
        RPCResult{
            RPCResult::Type::ARR, "", "",
            {
                {RPCResult::Type::OBJ, "", "",
                {
                    {RPCResult::Type::STR, "pq_id", "PQ identity id"},
                    {RPCResult::Type::STR, "algorithm", "Post-quantum algorithm"},
                    {RPCResult::Type::STR, "label", "Key label"},
                    {RPCResult::Type::NUM_TIME, "created_at", "Creation timestamp"},
                    {RPCResult::Type::STR_HEX, "commitment_sha256", "32-byte commitment hash"},
                }},
            }
        },
        RPCExamples{HelpExampleCli("listpqkeys", "")},
        [&](const RPCHelpMan& self, const JSONRPCRequest& request) -> UniValue
        {
            std::shared_ptr<CWallet> const pwallet = GetWalletForJSONRPCRequest(request);
            if (!pwallet) return NullUniValue;

            LOCK(pwallet->cs_wallet);
            const UniValue ks = LoadPQKeystore(GetPQKeystorePath(*pwallet));
            UniValue arr(UniValue::VARR);
            for (const std::string& key : ks.getKeys()) {
                const UniValue& rec = ks[key];
                UniValue item(UniValue::VOBJ);
                item.pushKV("pq_id", key);
                item.pushKV("algorithm", rec["algorithm"].get_str());
                item.pushKV("label", rec["label"].get_str());
                item.pushKV("created_at", rec["created_at"].getInt<int64_t>());
                item.pushKV("commitment_sha256", rec["commitment_sha256"].get_str());
                arr.push_back(item);
            }
            return arr;
        },
    };
}

RPCHelpMan signpqmessage()
{
    return RPCHelpMan{"signpqmessage",
        "\nSign a UTF-8 message using a stored NIST FIPS 204 ML-DSA-65 post-quantum private key.\n"
        + HELP_REQUIRING_PASSPHRASE,
        {
            {"pq_id", RPCArg::Type::STR, RPCArg::Optional::NO, "The pq_id returned by getnewpqkey."},
            {"message", RPCArg::Type::STR, RPCArg::Optional::NO, "The message string to sign."},
        },
        RPCResult{
            RPCResult::Type::OBJ, "", "",
            {
                {RPCResult::Type::STR, "pq_id", "PQ identity id"},
                {RPCResult::Type::STR, "algorithm", "NIST FIPS 204 ML-DSA-65"},
                {RPCResult::Type::NUM, "signature_bytes", "Signature length in bytes (3309)"},
                {RPCResult::Type::STR_HEX, "signature_hex", "Hex-encoded ML-DSA-65 signature"},
                {RPCResult::Type::STR_HEX, "pubkey_hex", "Hex-encoded ML-DSA-65 public key"},
            }
        },
        RPCExamples{HelpExampleCli("signpqmessage", "\"pq1_...\" \"korsh sovereign l1\"")},
        [&](const RPCHelpMan& self, const JSONRPCRequest& request) -> UniValue
        {
            std::shared_ptr<CWallet> const pwallet = GetWalletForJSONRPCRequest(request);
            if (!pwallet) return NullUniValue;

            LOCK(pwallet->cs_wallet);
            EnsureWalletIsUnlocked(*pwallet);

            const std::string pq_id = request.params[0].get_str();
            const std::string msg_str = request.params[1].get_str();

            const UniValue ks = LoadPQKeystore(GetPQKeystorePath(*pwallet));
            if (!ks.exists(pq_id)) {
                throw JSONRPCError(RPC_INVALID_ADDRESS_OR_KEY, "PQ key id not found in wallet");
            }
            const UniValue& rec = ks[pq_id];
            std::string seckey_hex = rec["seckey_hex"].get_str();
            std::vector<uint8_t> seckey = ParseHex(seckey_hex);
            memory_cleanse(seckey_hex.data(), seckey_hex.size());
            const std::string pubkey_hex = rec["pubkey_hex"].get_str();
            const std::vector<uint8_t> msg(msg_str.begin(), msg_str.end());

            std::vector<uint8_t> sig;
            const bool ok = korsh::pq::SignMessage(seckey, msg, sig);
            memory_cleanse(seckey.data(), seckey.size());
            if (!ok) {
                throw JSONRPCError(RPC_INTERNAL_ERROR, "ML-DSA-65 signing failed");
            }

            UniValue res(UniValue::VOBJ);
            res.pushKV("pq_id", pq_id);
            res.pushKV("algorithm", korsh::pq::MLDSA65_ALGORITHM_NAME);
            res.pushKV("signature_bytes", static_cast<int>(sig.size()));
            res.pushKV("signature_hex", HexStr(sig));
            res.pushKV("pubkey_hex", pubkey_hex);
            return res;
        },
    };
}

RPCHelpMan commitpqidentity()
{
    return RPCHelpMan{"commitpqidentity",
        "\nAnchor a lightweight 32-byte ML-DSA-65 public key commitment on L1 via OP_RETURN v1 (Type 0x04).\n"
        + HELP_REQUIRING_PASSPHRASE,
        {
            {"pq_id", RPCArg::Type::STR, RPCArg::Optional::NO, "The pq_id returned by getnewpqkey."},
            {"sequence", RPCArg::Type::NUM, RPCArg::Default{0}, "Optional sequence number (default: 0)."},
        },
        RPCResult{
            RPCResult::Type::OBJ, "", "",
            {
                {RPCResult::Type::STR_HEX, "txid", "Broadcast OP_RETURN v1 commitment txid"},
                {RPCResult::Type::STR, "pq_id", "PQ identity id"},
                {RPCResult::Type::STR, "type", "pqcommit"},
                {RPCResult::Type::NUM, "type_code", "4"},
                {RPCResult::Type::STR_HEX, "hash", "Anchored 32-byte SHA-256 commitment"},
                {RPCResult::Type::NUM, "sequence", "Sequence number"},
                {RPCResult::Type::STR_HEX, "payload_hex", "Canonical OP_RETURN v1 payload hex"},
                {RPCResult::Type::NUM, "payload_bytes", "Payload byte length"},
            }
        },
        RPCExamples{HelpExampleCli("commitpqidentity", "\"pq1_...\" 1")},
        [&](const RPCHelpMan& self, const JSONRPCRequest& request) -> UniValue
        {
            std::shared_ptr<CWallet> const pwallet = GetWalletForJSONRPCRequest(request);
            if (!pwallet) return NullUniValue;

            LOCK(pwallet->cs_wallet);
            EnsureWalletIsUnlocked(*pwallet);

            const std::string pq_id = request.params[0].get_str();
            uint32_t seq = 0;
            if (!request.params[1].isNull()) {
                const int64_t s = request.params[1].getInt<int64_t>();
                if (s < 0 || s > 0xFFFFFFFFLL) {
                    throw JSONRPCError(RPC_INVALID_PARAMETER, "Sequence must be a uint32");
                }
                seq = static_cast<uint32_t>(s);
            }

            const UniValue ks = LoadPQKeystore(GetPQKeystorePath(*pwallet));
            if (!ks.exists(pq_id)) {
                throw JSONRPCError(RPC_INVALID_ADDRESS_OR_KEY, "PQ key id not found in wallet");
            }
            const UniValue& rec = ks[pq_id];
            const std::vector<uint8_t> pubkey = ParseHex(rec["pubkey_hex"].get_str());
            const uint256 commitment = korsh::pq::ComputePublicKeyCommitment(pubkey);

            korsh::AuditAnchor anchor;
            anchor.type = korsh::AuditAnchorType::PQ_KEY_COMMITMENT;
            anchor.hash = commitment;
            anchor.sequence = seq;
            const std::string meta = "ML-DSA-65";
            anchor.metadata.assign(meta.begin(), meta.end());

            UniValue res = BroadcastAuditAnchorTx(*pwallet, anchor);
            res.pushKV("pq_id", pq_id);
            return res;
        },
    };
}

} // namespace wallet
