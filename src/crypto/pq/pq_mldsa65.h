// Copyright (c) 2026 The Korsh Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_CRYPTO_PQ_PQ_MLDSA65_H
#define BITCOIN_CRYPTO_PQ_PQ_MLDSA65_H

#include <uint256.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace korsh::pq {

// NIST FIPS 204 ML-DSA-65 (Dilithium3) exact byte sizes
static constexpr size_t MLDSA65_PUBLICKEY_BYTES = 1952;
static constexpr size_t MLDSA65_SECRETKEY_BYTES = 4032;
static constexpr size_t MLDSA65_SIGNATURE_BYTES = 3309;
static constexpr const char* MLDSA65_ALGORITHM_NAME = "ML-DSA-65 (NIST FIPS 204)";
static constexpr const char* MLDSA65_DOMAIN_CTX = "KORSH-PQ-V1";

struct MLDSA65KeyPair {
    std::vector<uint8_t> pubkey; // 1952 bytes
    std::vector<uint8_t> seckey; // 4032 bytes
};

/** Generate a fresh NIST FIPS 204 ML-DSA-65 key pair using Korsh Core GetStrongRandBytes CSPRNG. */
bool GenerateKeyPair(MLDSA65KeyPair& out);

/** Compute deterministic 32-byte SHA-256 identity commitment of an ML-DSA-65 public key. */
uint256 ComputePublicKeyCommitment(const std::vector<uint8_t>& pubkey);

/** Sign arbitrary message bytes with ML-DSA-65 using domain context "KORSH-PQ-V1". */
bool SignMessage(const std::vector<uint8_t>& seckey,
                 const std::vector<uint8_t>& message,
                 std::vector<uint8_t>& signature_out);

/** Verify an ML-DSA-65 signature over message bytes using domain context "KORSH-PQ-V1". */
bool VerifyMessage(const std::vector<uint8_t>& pubkey,
                   const std::vector<uint8_t>& signature,
                   const std::vector<uint8_t>& message);

} // namespace korsh::pq

#endif // BITCOIN_CRYPTO_PQ_PQ_MLDSA65_H
