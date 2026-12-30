// Copyright (c) 2026 The Korsh Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <audit_anchor.h>
#include <chain.h>
#include <chainparams.h>
#include <crypto/pq/pq_mldsa65.h>
#include <index/txindex.h>
#include <node/blockstorage.h>
#include <node/context.h>
#include <rpc/blockchain.h>
#include <rpc/server.h>
#include <rpc/server_util.h>
#include <rpc/util.h>
#include <txmempool.h>
#include <univalue.h>
#include <util/strencodings.h>
#include <validation.h>

#include <cctype>
#include <string>
#include <vector>

static std::string MetadataToPrintableUtf8(const std::vector<unsigned char>& meta)
{
    std::string out;
    out.reserve(meta.size());
    for (unsigned char c : meta) {
        if (c >= 0x20 && c <= 0x7E) {
            out.push_back(static_cast<char>(c));
        } else {
            return "";
        }
    }
    return out;
}

static UniValue AnchorToUniValue(const korsh::AuditAnchor& anchor, const std::vector<unsigned char>& payload)
{
    UniValue obj(UniValue::VOBJ);
    obj.pushKV("valid", true);
    obj.pushKV("magic", "KSH1");
    obj.pushKV("version", static_cast<int>(anchor.version));
    obj.pushKV("type_code", static_cast<int>(anchor.type));
    obj.pushKV("type", korsh::AuditAnchorTypeToString(anchor.type));
    obj.pushKV("hash", anchor.hash.GetHex());
    obj.pushKV("sequence", static_cast<int64_t>(anchor.sequence));
    obj.pushKV("metadata_hex", HexStr(anchor.metadata));
    const std::string utf8 = MetadataToPrintableUtf8(anchor.metadata);
    if (!utf8.empty()) {
        obj.pushKV("metadata_utf8", utf8);
    }
    obj.pushKV("payload_hex", HexStr(payload));
    obj.pushKV("payload_bytes", static_cast<int>(payload.size()));
    return obj;
}

static RPCHelpMan decodeauditanchor()
{
    return RPCHelpMan{"decodeauditanchor",
        "\nDecode and validate a Korsh OP_RETURN v1 immutable audit anchor from raw scriptPubKey hex or payload hex.\n",
        {
            {"hexstring", RPCArg::Type::STR_HEX, RPCArg::Optional::NO, "The hex-encoded OP_RETURN scriptPubKey or KSH1 v1 payload."},
        },
        RPCResult{
            RPCResult::Type::OBJ, "", "",
            {
                {RPCResult::Type::BOOL, "valid", "Whether the payload conforms to Korsh OP_RETURN v1"},
                {RPCResult::Type::STR, "magic", "Protocol magic header (KSH1)"},
                {RPCResult::Type::NUM, "version", "Protocol version (1)"},
                {RPCResult::Type::NUM, "type_code", "Numeric anchor type (1=por, 2=oracle, 3=state, 4=pqcommit)"},
                {RPCResult::Type::STR, "type", "Human-readable anchor type"},
                {RPCResult::Type::STR_HEX, "hash", "32-byte SHA-256 or Merkle root digest"},
                {RPCResult::Type::NUM, "sequence", "Monotonic sequence or epoch number"},
                {RPCResult::Type::STR_HEX, "metadata_hex", "Optional metadata bytes in hex"},
                {RPCResult::Type::STR, "metadata_utf8", /*optional=*/true, "Printable ASCII/UTF-8 metadata when applicable"},
                {RPCResult::Type::STR_HEX, "payload_hex", "Canonical OP_RETURN v1 payload hex"},
                {RPCResult::Type::NUM, "payload_bytes", "Payload byte length (42..80)"},
            }
        },
        RPCExamples{
            HelpExampleCli("decodeauditanchor", "\"6a2a4b534831...\"")
        },
        [&](const RPCHelpMan& self, const JSONRPCRequest& request) -> UniValue
        {
            const std::vector<unsigned char> raw = ParseHexV(request.params[0], "hexstring");
            korsh::AuditAnchor anchor;
            std::vector<unsigned char> payload;
            std::string err;

            const CScript script(raw.begin(), raw.end());
            if (!korsh::ParseAuditAnchorScript(script, anchor)) {
                if (!korsh::ParseAuditAnchorPayload(raw, anchor)) {
                    throw JSONRPCError(RPC_DESERIALIZATION_ERROR, "Invalid Korsh OP_RETURN v1 audit anchor");
                }
            }
            if (!korsh::BuildAuditAnchorPayload(anchor, payload, err)) {
                throw JSONRPCError(RPC_INTERNAL_ERROR, err);
            }
            return AnchorToUniValue(anchor, payload);
        },
    };
}

static RPCHelpMan verifyauditanchor()
{
    return RPCHelpMan{"verifyauditanchor",
        "\nVerify a Korsh OP_RETURN v1 immutable audit anchor transaction on-chain or in the mempool.\n",
        {
            {"txid", RPCArg::Type::STR_HEX, RPCArg::Optional::NO, "The transaction id containing the OP_RETURN v1 anchor."},
            {"blockhash", RPCArg::Type::STR_HEX, RPCArg::Optional::OMITTED_NAMED_ARG, "Optional block hash to look up the transaction without -txindex."},
        },
        RPCResult{
            RPCResult::Type::OBJ, "", "",
            {
                {RPCResult::Type::BOOL, "valid", "Whether a valid Korsh OP_RETURN v1 anchor was found"},
                {RPCResult::Type::STR_HEX, "txid", "Transaction id"},
                {RPCResult::Type::NUM, "vout", "Output index containing the OP_RETURN v1 anchor"},
                {RPCResult::Type::STR, "magic", "Protocol magic header (KSH1)"},
                {RPCResult::Type::NUM, "version", "Protocol version (1)"},
                {RPCResult::Type::NUM, "type_code", "Numeric anchor type"},
                {RPCResult::Type::STR, "type", "Human-readable anchor type"},
                {RPCResult::Type::STR_HEX, "hash", "32-byte anchored digest"},
                {RPCResult::Type::NUM, "sequence", "Sequence or epoch number"},
                {RPCResult::Type::STR_HEX, "metadata_hex", "Optional metadata in hex"},
                {RPCResult::Type::STR, "metadata_utf8", /*optional=*/true, "Printable metadata when applicable"},
                {RPCResult::Type::STR_HEX, "payload_hex", "Canonical OP_RETURN v1 payload hex"},
                {RPCResult::Type::NUM, "payload_bytes", "Payload length in bytes"},
                {RPCResult::Type::STR_HEX, "blockhash", /*optional=*/true, "Block hash if confirmed"},
                {RPCResult::Type::NUM, "height", /*optional=*/true, "Block height if confirmed"},
                {RPCResult::Type::NUM, "confirmations", "Number of confirmations (0 if in mempool)"},
                {RPCResult::Type::NUM_TIME, "blocktime", /*optional=*/true, "Block timestamp if confirmed"},
            }
        },
        RPCExamples{
            HelpExampleCli("verifyauditanchor", "\"<txid>\"")
            + HelpExampleCli("verifyauditanchor", "\"<txid>\" \"<blockhash>\"")
        },
        [&](const RPCHelpMan& self, const JSONRPCRequest& request) -> UniValue
        {
            const node::NodeContext& node = EnsureAnyNodeContext(request.context);
            ChainstateManager& chainman = EnsureChainman(node);
            const uint256 txid = ParseHashV(request.params[0], "txid");

            const CBlockIndex* blockindex = nullptr;
            if (!request.params[1].isNull()) {
                const uint256 blockhash = ParseHashV(request.params[1], "blockhash");
                LOCK(cs_main);
                blockindex = chainman.m_blockman.LookupBlockIndex(blockhash);
                if (!blockindex) {
                    throw JSONRPCError(RPC_INVALID_ADDRESS_OR_KEY, "Block hash not found");
                }
            }

            if (g_txindex && !blockindex) {
                g_txindex->BlockUntilSyncedToCurrentChain();
            }

            uint256 hash_block;
            const CTransactionRef tx = node::GetTransaction(blockindex, node.mempool.get(), txid, Params().GetConsensus(), hash_block);
            if (!tx) {
                throw JSONRPCError(RPC_INVALID_ADDRESS_OR_KEY,
                    "Transaction not found. Enable -txindex or pass the confirming blockhash.");
            }

            korsh::AuditAnchor anchor;
            int found_vout = -1;
            for (size_t i = 0; i < tx->vout.size(); ++i) {
                if (korsh::ParseAuditAnchorScript(tx->vout[i].scriptPubKey, anchor)) {
                    found_vout = static_cast<int>(i);
                    break;
                }
            }
            if (found_vout < 0) {
                throw JSONRPCError(RPC_VERIFY_ERROR, "Transaction does not contain a valid Korsh OP_RETURN v1 audit anchor");
            }

            std::vector<unsigned char> payload;
            std::string err;
            if (!korsh::BuildAuditAnchorPayload(anchor, payload, err)) {
                throw JSONRPCError(RPC_INTERNAL_ERROR, err);
            }

            UniValue res = AnchorToUniValue(anchor, payload);
            res.pushKV("txid", txid.GetHex());
            res.pushKV("vout", found_vout);

            int confirmations = 0;
            if (!hash_block.IsNull()) {
                LOCK(cs_main);
                const CBlockIndex* pindex = chainman.m_blockman.LookupBlockIndex(hash_block);
                if (pindex && chainman.ActiveChain().Contains(pindex)) {
                    confirmations = chainman.ActiveChain().Height() - pindex->nHeight + 1;
                    res.pushKV("blockhash", hash_block.GetHex());
                    res.pushKV("height", pindex->nHeight);
                    res.pushKV("blocktime", pindex->GetBlockTime());
                }
            }
            res.pushKV("confirmations", confirmations);
            return res;
        },
    };
}

static RPCHelpMan verifypqmessage()
{
    return RPCHelpMan{"verifypqmessage",
        "\nVerify a NIST FIPS 204 ML-DSA-65 (Dilithium3) post-quantum message signature.\n",
        {
            {"pubkey_hex", RPCArg::Type::STR_HEX, RPCArg::Optional::NO, "Hex-encoded 1952-byte ML-DSA-65 public key."},
            {"signature_hex", RPCArg::Type::STR_HEX, RPCArg::Optional::NO, "Hex-encoded 3309-byte ML-DSA-65 signature."},
            {"message", RPCArg::Type::STR, RPCArg::Optional::NO, "UTF-8 message string that was signed."},
        },
        RPCResult{
            RPCResult::Type::OBJ, "", "",
            {
                {RPCResult::Type::BOOL, "valid", "Whether the ML-DSA-65 signature is cryptographically valid"},
                {RPCResult::Type::STR, "algorithm", "Post-quantum algorithm identifier"},
                {RPCResult::Type::STR_HEX, "commitment_sha256", "Deterministic 32-byte SHA-256 identity commitment of pubkey"},
            }
        },
        RPCExamples{
            HelpExampleCli("verifypqmessage", "\"<pubkey_hex>\" \"<signature_hex>\" \"hello korsh\"")
        },
        [&](const RPCHelpMan& self, const JSONRPCRequest& request) -> UniValue
        {
            const std::vector<unsigned char> pubkey = ParseHexV(request.params[0], "pubkey_hex");
            const std::vector<unsigned char> sig = ParseHexV(request.params[1], "signature_hex");
            const std::string msg_str = request.params[2].get_str();
            const std::vector<uint8_t> msg(msg_str.begin(), msg_str.end());

            if (pubkey.size() != korsh::pq::MLDSA65_PUBLICKEY_BYTES) {
                throw JSONRPCError(RPC_INVALID_PARAMETER, "Invalid ML-DSA-65 public key length (expected 1952 bytes)");
            }
            if (sig.size() != korsh::pq::MLDSA65_SIGNATURE_BYTES) {
                throw JSONRPCError(RPC_INVALID_PARAMETER, "Invalid ML-DSA-65 signature length (expected 3309 bytes)");
            }

            const bool ok = korsh::pq::VerifyMessage(pubkey, sig, msg);
            UniValue res(UniValue::VOBJ);
            res.pushKV("valid", ok);
            res.pushKV("algorithm", korsh::pq::MLDSA65_ALGORITHM_NAME);
            res.pushKV("commitment_sha256", korsh::pq::ComputePublicKeyCommitment(pubkey).GetHex());
            return res;
        },
    };
}

void RegisterAuditRPCCommands(CRPCTable& t)
{
    static const CRPCCommand commands[] = {
        {"blockchain", &decodeauditanchor},
        {"blockchain", &verifyauditanchor},
        {"util", &verifypqmessage},
    };
    for (const auto& c : commands) {
        t.appendCommand(c.name, &c);
    }
}
