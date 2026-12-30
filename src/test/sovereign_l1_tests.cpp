// Copyright (c) 2026 The Korsh Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <audit_anchor.h>
#include <crypto/pq/pq_mldsa65.h>
#include <script/standard.h>
#include <uint256.h>
#include <test/util/setup_common.h>

#include <boost/test/unit_test.hpp>

#include <string>
#include <vector>

BOOST_FIXTURE_TEST_SUITE(sovereign_l1_tests, BasicTestingSetup)

BOOST_AUTO_TEST_CASE(op_return_v1_roundtrip_and_bounds)
{
    korsh::AuditAnchor anchor;
    anchor.type = korsh::AuditAnchorType::PROOF_OF_RESERVES;
    anchor.hash = uint256S("8f3cefccdb075bb487f090e9811ac067d655f53c80c07b72ff6a08a3372bcd75");
    anchor.sequence = 42;
    const std::string meta = "epoch-2026-q4";
    anchor.metadata.assign(meta.begin(), meta.end());

    CScript script;
    std::string err;
    BOOST_CHECK(korsh::BuildAuditAnchorScript(anchor, script, err));
    BOOST_CHECK(script.size() <= MAX_OP_RETURN_RELAY);

    korsh::AuditAnchor decoded;
    BOOST_CHECK(korsh::ParseAuditAnchorScript(script, decoded));
    BOOST_CHECK_EQUAL(decoded.version, korsh::AUDIT_ANCHOR_VERSION_1);
    BOOST_CHECK(decoded.type == korsh::AuditAnchorType::PROOF_OF_RESERVES);
    BOOST_CHECK(decoded.hash == anchor.hash);
    BOOST_CHECK_EQUAL(decoded.sequence, 42U);
    BOOST_CHECK(decoded.metadata == anchor.metadata);

    // Reject oversized metadata (>38 bytes)
    korsh::AuditAnchor oversized = anchor;
    oversized.metadata.assign(39, 0x41);
    std::vector<unsigned char> payload;
    BOOST_CHECK(!korsh::BuildAuditAnchorPayload(oversized, payload, err));

    // Reject null hash
    korsh::AuditAnchor null_hash = anchor;
    null_hash.hash = uint256();
    BOOST_CHECK(!korsh::BuildAuditAnchorPayload(null_hash, payload, err));

    // Reject corrupted magic
    BOOST_CHECK(korsh::BuildAuditAnchorPayload(anchor, payload, err));
    payload[0] = 'X';
    BOOST_CHECK(!korsh::ParseAuditAnchorPayload(payload, decoded));
}

BOOST_AUTO_TEST_CASE(mldsa65_fips204_sign_verify_and_commitment)
{
    korsh::pq::MLDSA65KeyPair kp;
    BOOST_REQUIRE(korsh::pq::GenerateKeyPair(kp));
    BOOST_CHECK_EQUAL(kp.pubkey.size(), korsh::pq::MLDSA65_PUBLICKEY_BYTES);
    BOOST_CHECK_EQUAL(kp.seckey.size(), korsh::pq::MLDSA65_SECRETKEY_BYTES);

    const std::string msg_str = "Korsh Sovereign L1 Post-Quantum Attestation";
    const std::vector<uint8_t> msg(msg_str.begin(), msg_str.end());

    std::vector<uint8_t> sig;
    BOOST_REQUIRE(korsh::pq::SignMessage(kp.seckey, msg, sig));
    BOOST_CHECK_EQUAL(sig.size(), korsh::pq::MLDSA65_SIGNATURE_BYTES);

    // Valid signature passes
    BOOST_CHECK(korsh::pq::VerifyMessage(kp.pubkey, sig, msg));

    // Tampered message fails
    std::vector<uint8_t> bad_msg = msg;
    bad_msg[0] ^= 0x01;
    BOOST_CHECK(!korsh::pq::VerifyMessage(kp.pubkey, sig, bad_msg));

    // Tampered signature fails
    std::vector<uint8_t> bad_sig = sig;
    bad_sig[10] ^= 0x80;
    BOOST_CHECK(!korsh::pq::VerifyMessage(kp.pubkey, bad_sig, msg));

    // Commitment fits into OP_RETURN v1 Type 0x04
    const uint256 commit = korsh::pq::ComputePublicKeyCommitment(kp.pubkey);
    BOOST_CHECK(!commit.IsNull());

    korsh::AuditAnchor pq_anchor;
    pq_anchor.type = korsh::AuditAnchorType::PQ_KEY_COMMITMENT;
    pq_anchor.hash = commit;
    pq_anchor.sequence = 1;
    CScript pq_script;
    std::string err;
    BOOST_CHECK(korsh::BuildAuditAnchorScript(pq_anchor, pq_script, err));
    BOOST_CHECK(pq_script.size() <= MAX_OP_RETURN_RELAY);
}

BOOST_AUTO_TEST_SUITE_END()
