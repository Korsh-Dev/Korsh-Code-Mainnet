// Copyright (c) 2026 The Korsh Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <crypto/pq/pq_mldsa65.h>

#include <crypto/sha256.h>
#include <random.h>
#include <span.h>

#include <cstring>

extern "C" {
#define DILITHIUM_MODE 3
#include <crypto/pq/mldsa65/api.h>

// Provide CSPRNG entropy for pq-crystals ML-DSA-65 backed directly by Korsh Core GetStrongRandBytes.
// Namespaced as korsh_pq_randombytes to prevent static-link collisions with libsodium's randombytes().
void korsh_pq_randombytes(uint8_t* out, size_t outlen)
{
    GetStrongRandBytes(Span<unsigned char>(out, outlen));
}
}

static_assert(pqcrystals_dilithium3_PUBLICKEYBYTES == korsh::pq::MLDSA65_PUBLICKEY_BYTES, "ML-DSA-65 pk size mismatch");
static_assert(pqcrystals_dilithium3_SECRETKEYBYTES == korsh::pq::MLDSA65_SECRETKEY_BYTES, "ML-DSA-65 sk size mismatch");
static_assert(pqcrystals_dilithium3_BYTES == korsh::pq::MLDSA65_SIGNATURE_BYTES, "ML-DSA-65 sig size mismatch");

namespace korsh::pq {

bool GenerateKeyPair(MLDSA65KeyPair& out)
{
    out.pubkey.assign(MLDSA65_PUBLICKEY_BYTES, 0);
    out.seckey.assign(MLDSA65_SECRETKEY_BYTES, 0);
    return pqcrystals_dilithium3_ref_keypair(out.pubkey.data(), out.seckey.data()) == 0;
}

uint256 ComputePublicKeyCommitment(const std::vector<uint8_t>& pubkey)
{
    if (pubkey.size() != MLDSA65_PUBLICKEY_BYTES) {
        return uint256();
    }
    uint256 digest;
    CSHA256 hasher;
    static constexpr const char* PREFIX = "KORSH-PQ-COMMIT-V1:";
    hasher.Write(reinterpret_cast<const unsigned char*>(PREFIX), std::strlen(PREFIX));
    hasher.Write(pubkey.data(), pubkey.size());
    hasher.Finalize(digest.begin());
    return digest;
}

bool SignMessage(const std::vector<uint8_t>& seckey,
                 const std::vector<uint8_t>& message,
                 std::vector<uint8_t>& signature_out)
{
    if (seckey.size() != MLDSA65_SECRETKEY_BYTES) {
        return false;
    }
    signature_out.assign(MLDSA65_SIGNATURE_BYTES, 0);
    size_t siglen = 0;
    const auto* ctx = reinterpret_cast<const uint8_t*>(MLDSA65_DOMAIN_CTX);
    const size_t ctxlen = std::strlen(MLDSA65_DOMAIN_CTX);
    const int rc = pqcrystals_dilithium3_ref_signature(
        signature_out.data(),
        &siglen,
        message.empty() ? nullptr : message.data(),
        message.size(),
        ctx,
        ctxlen,
        seckey.data());
    if (rc != 0 || siglen != MLDSA65_SIGNATURE_BYTES) {
        signature_out.clear();
        return false;
    }
    return true;
}

bool VerifyMessage(const std::vector<uint8_t>& pubkey,
                   const std::vector<uint8_t>& signature,
                   const std::vector<uint8_t>& message)
{
    if (pubkey.size() != MLDSA65_PUBLICKEY_BYTES || signature.size() != MLDSA65_SIGNATURE_BYTES) {
        return false;
    }
    const auto* ctx = reinterpret_cast<const uint8_t*>(MLDSA65_DOMAIN_CTX);
    const size_t ctxlen = std::strlen(MLDSA65_DOMAIN_CTX);
    return pqcrystals_dilithium3_ref_verify(
               signature.data(),
               signature.size(),
               message.empty() ? nullptr : message.data(),
               message.size(),
               ctx,
               ctxlen,
               pubkey.data()) == 0;
}

} // namespace korsh::pq
