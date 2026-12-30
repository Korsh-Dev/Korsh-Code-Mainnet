// Copyright (c) 2026 The Korsh Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <audit_anchor.h>

#include <cstring>

namespace korsh {

std::string AuditAnchorTypeToString(AuditAnchorType type)
{
    switch (type) {
    case AuditAnchorType::PROOF_OF_RESERVES:
        return "por";
    case AuditAnchorType::ORACLE_ATTESTATION:
        return "oracle";
    case AuditAnchorType::STATE_CERTIFICATION:
        return "state";
    case AuditAnchorType::PQ_KEY_COMMITMENT:
        return "pqcommit";
    }
    return "unknown";
}

bool ParseAuditAnchorType(const std::string& str, AuditAnchorType& type_out)
{
    std::string lower;
    lower.reserve(str.size());
    for (unsigned char c : str) {
        if (c >= 'A' && c <= 'Z') {
            lower.push_back(static_cast<char>(c + ('a' - 'A')));
        } else {
            lower.push_back(static_cast<char>(c));
        }
    }

    if (lower == "por" || lower == "proof_of_reserves" || lower == "1") {
        type_out = AuditAnchorType::PROOF_OF_RESERVES;
        return true;
    }
    if (lower == "oracle" || lower == "oracle_attestation" || lower == "2") {
        type_out = AuditAnchorType::ORACLE_ATTESTATION;
        return true;
    }
    if (lower == "state" || lower == "state_certification" || lower == "3") {
        type_out = AuditAnchorType::STATE_CERTIFICATION;
        return true;
    }
    if (lower == "pqcommit" || lower == "pq_key_commitment" || lower == "4") {
        type_out = AuditAnchorType::PQ_KEY_COMMITMENT;
        return true;
    }
    return false;
}

static bool IsValidAnchorTypeByte(uint8_t b)
{
    return b >= static_cast<uint8_t>(AuditAnchorType::PROOF_OF_RESERVES) &&
           b <= static_cast<uint8_t>(AuditAnchorType::PQ_KEY_COMMITMENT);
}

bool BuildAuditAnchorPayload(const AuditAnchor& anchor, std::vector<unsigned char>& payload_out, std::string& err_out)
{
    if (anchor.version != AUDIT_ANCHOR_VERSION_1) {
        err_out = "Unsupported OP_RETURN audit anchor version (expected 1)";
        return false;
    }
    if (!IsValidAnchorTypeByte(static_cast<uint8_t>(anchor.type))) {
        err_out = "Invalid audit anchor type";
        return false;
    }
    if (anchor.hash.IsNull()) {
        err_out = "Audit anchor hash must be a non-zero 32-byte digest";
        return false;
    }
    if (anchor.metadata.size() > AUDIT_ANCHOR_MAX_METADATA_SIZE) {
        err_out = "Metadata exceeds maximum 38 bytes for OP_RETURN v1";
        return false;
    }

    payload_out.clear();
    payload_out.reserve(AUDIT_ANCHOR_HEADER_SIZE + anchor.metadata.size());

    // 4B Magic: "KSH1"
    payload_out.insert(payload_out.end(), std::begin(AUDIT_ANCHOR_MAGIC), std::end(AUDIT_ANCHOR_MAGIC));
    // 1B Version
    payload_out.push_back(anchor.version);
    // 1B Type
    payload_out.push_back(static_cast<uint8_t>(anchor.type));
    // 32B Hash (big-endian wire order matching hex display)
    std::vector<unsigned char> hash_bytes(anchor.hash.begin(), anchor.hash.end());
    std::reverse(hash_bytes.begin(), hash_bytes.end());
    payload_out.insert(payload_out.end(), hash_bytes.begin(), hash_bytes.end());
    // 4B Sequence (big-endian uint32)
    payload_out.push_back(static_cast<unsigned char>((anchor.sequence >> 24) & 0xFF));
    payload_out.push_back(static_cast<unsigned char>((anchor.sequence >> 16) & 0xFF));
    payload_out.push_back(static_cast<unsigned char>((anchor.sequence >> 8) & 0xFF));
    payload_out.push_back(static_cast<unsigned char>(anchor.sequence & 0xFF));
    // 0..38B Metadata
    payload_out.insert(payload_out.end(), anchor.metadata.begin(), anchor.metadata.end());

    return true;
}

bool BuildAuditAnchorScript(const AuditAnchor& anchor, CScript& script_out, std::string& err_out)
{
    std::vector<unsigned char> payload;
    if (!BuildAuditAnchorPayload(anchor, payload, err_out)) {
        return false;
    }
    script_out = CScript() << OP_RETURN << payload;
    return true;
}

bool ParseAuditAnchorPayload(const std::vector<unsigned char>& payload, AuditAnchor& anchor_out)
{
    if (payload.size() < AUDIT_ANCHOR_HEADER_SIZE || payload.size() > AUDIT_ANCHOR_MAX_PAYLOAD_SIZE) {
        return false;
    }
    if (std::memcmp(payload.data(), AUDIT_ANCHOR_MAGIC, sizeof(AUDIT_ANCHOR_MAGIC)) != 0) {
        return false;
    }
    if (payload[4] != AUDIT_ANCHOR_VERSION_1) {
        return false;
    }
    if (!IsValidAnchorTypeByte(payload[5])) {
        return false;
    }

    AuditAnchor parsed;
    parsed.version = payload[4];
    parsed.type = static_cast<AuditAnchorType>(payload[5]);

    std::vector<unsigned char> hash_le(payload.begin() + 6, payload.begin() + 38);
    std::reverse(hash_le.begin(), hash_le.end());
    parsed.hash = uint256(hash_le);
    if (parsed.hash.IsNull()) {
        return false;
    }

    parsed.sequence = (static_cast<uint32_t>(payload[38]) << 24) |
                      (static_cast<uint32_t>(payload[39]) << 16) |
                      (static_cast<uint32_t>(payload[40]) << 8) |
                      static_cast<uint32_t>(payload[41]);

    parsed.metadata.assign(payload.begin() + AUDIT_ANCHOR_HEADER_SIZE, payload.end());
    anchor_out = std::move(parsed);
    return true;
}

bool ParseAuditAnchorScript(const CScript& script, AuditAnchor& anchor_out)
{
    CScript::const_iterator pc = script.begin();
    opcodetype opcode;
    std::vector<unsigned char> data;

    if (!script.GetOp(pc, opcode) || opcode != OP_RETURN) {
        return false;
    }
    if (!script.GetOp(pc, opcode, data) || pc != script.end()) {
        return false;
    }
    return ParseAuditAnchorPayload(data, anchor_out);
}

} // namespace korsh
