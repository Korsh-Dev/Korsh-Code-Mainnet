// Copyright (c) 2026 The Korsh Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_AUDIT_ANCHOR_H
#define BITCOIN_AUDIT_ANCHOR_H

#include <script/script.h>
#include <uint256.h>

#include <cstdint>
#include <string>
#include <vector>

namespace korsh {

static constexpr uint8_t AUDIT_ANCHOR_MAGIC[4] = {'K', 'S', 'H', '1'};
static constexpr uint8_t AUDIT_ANCHOR_VERSION_1 = 0x01;
static constexpr size_t AUDIT_ANCHOR_HEADER_SIZE = 4 + 1 + 1 + 32 + 4; // 42 bytes
static constexpr size_t AUDIT_ANCHOR_MAX_PAYLOAD_SIZE = 80;            // Fits within 83B MAX_OP_RETURN_RELAY
static constexpr size_t AUDIT_ANCHOR_MAX_METADATA_SIZE =
    AUDIT_ANCHOR_MAX_PAYLOAD_SIZE - AUDIT_ANCHOR_HEADER_SIZE;          // 38 bytes

enum class AuditAnchorType : uint8_t {
    PROOF_OF_RESERVES   = 0x01,
    ORACLE_ATTESTATION  = 0x02,
    STATE_CERTIFICATION = 0x03,
    PQ_KEY_COMMITMENT   = 0x04,
};

struct AuditAnchor {
    uint8_t version{AUDIT_ANCHOR_VERSION_1};
    AuditAnchorType type{AuditAnchorType::STATE_CERTIFICATION};
    uint256 hash;
    uint32_t sequence{0};
    std::vector<unsigned char> metadata;
};

std::string AuditAnchorTypeToString(AuditAnchorType type);
bool ParseAuditAnchorType(const std::string& str, AuditAnchorType& type_out);

bool BuildAuditAnchorPayload(const AuditAnchor& anchor, std::vector<unsigned char>& payload_out, std::string& err_out);
bool BuildAuditAnchorScript(const AuditAnchor& anchor, CScript& script_out, std::string& err_out);

bool ParseAuditAnchorPayload(const std::vector<unsigned char>& payload, AuditAnchor& anchor_out);
bool ParseAuditAnchorScript(const CScript& script, AuditAnchor& anchor_out);

} // namespace korsh

#endif // BITCOIN_AUDIT_ANCHOR_H
