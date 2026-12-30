# Korsh Core [KSH]

<p align="center">
  <img src="doc/korsh-logo.png" alt="Korsh (KSH)" width="150">
</p>

**Sovereign Layer-1 blockchain enforcing Multi-Algorithm Proof-of-Work (`YesPower` + `SHA-256d` + `X11`), deterministic Anti-51% consensus, immutable `OP_RETURN v1` on-chain audit anchors, and optional NIST FIPS 204 (`ML-DSA-65`) post-quantum cryptography.**

[![Release](https://img.shields.io/badge/release-v0.1.0-0ea5e9.svg)](https://github.com/Korsh-Dev/Korsh-Code-Mainnet/releases/tag/v0.1.0)
[![Hard Fork](https://img.shields.io/badge/Mainnet_Hard_Fork-Block_152%2C000-f59e0b.svg)](doc/release-notes/korsh/release-notes-0.1.0.md)
[![Windows Build](https://github.com/Korsh-Dev/Korsh-Code-Mainnet/actions/workflows/build-windows-msys2.yml/badge.svg)](https://github.com/Korsh-Dev/Korsh-Code-Mainnet/actions/workflows/build-windows-msys2.yml)
[![Post-Quantum](https://img.shields.io/badge/PQ-NIST_FIPS_204_ML--DSA--65-10b981.svg)](doc/release-notes/korsh/release-notes-0.1.0.md)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](COPYING)

**Official Website:** https://korsh.org · **Block Explorer:** https://explorer.korsh.org · **Releases:** [v0.1.0](https://github.com/Korsh-Dev/Korsh-Code-Mainnet/releases/tag/v0.1.0)

> [!IMPORTANT]
> **Mandatory Network Upgrade (`v0.1.0` — Sovereign L1):** All full nodes, miners, and Masternode operators must upgrade to **Korsh Core `v0.1.0`** before Mainnet block **`152,000`**. See [Release Notes v0.1.0](doc/release-notes/korsh/release-notes-0.1.0.md) for activation details and binary checksums.

---

## Quick Look

```bash
# Inspect node version and Multi-Algo chain state
korsh-cli getnetworkinfo
korsh-cli getblockchaininfo

# Anchor an immutable Proof-of-Reserves / state digest on L1 (OP_RETURN v1 — KSH1)
korsh-cli createauditanchor por 8f3cefccdb075bb487f090e9811ac067d655f53c80c07b72ff6a08a3372bcd75 1 6b6f7273682d706f722d7631

# Generate a NIST FIPS 204 ML-DSA-65 (Dilithium3) post-quantum key and commit its hash on-chain
korsh-cli getnewpqkey "treasury-pq"
korsh-cli commitpqidentity "<pq_id>"
```

---

## Sovereign L1 Architecture (`v0.1.0`)

Korsh is engineered strictly as a sovereign base layer — no token bloat or memecoin layers. Release `v0.1.0` introduces three base-layer pillars plus an anti-hit-and-run difficulty stabilizer:

| Component | Consensus / Implementation Detail |
| :--- | :--- |
| **Pillar 1 — Anti-51% Multi-Algo Cap** | Limits any single PoW algorithm (`yespower`, `sha256d`, `x11`) to **`N = 3`** consecutive blocks (`bad-algo-consecutive`), forcing cross-hardware cooperation across CPU, GPU, and ASIC miners. Includes a **`T = 900s`** (15 min) **Chain-Halt Escape Valve** validated against both `GetBlockTime()` and `GetMedianTimePast()`. Activates at Mainnet block **`152,000`**. |
| **Pillar 2 — `OP_RETURN v1` Audit Engine** | Binary `KSH1` anchor schema (`42–80` bytes, fits within `MAX_OP_RETURN_RELAY`) supporting `0x01` Proof of Reserves (`por`), `0x02` Oracle Attestation (`oracle`), `0x03` State Certification (`state`), and `0x04` Post-Quantum Key Commitment (`pqcommit`). Live immediately via `createauditanchor`, `verifyauditanchor`, and `decodeauditanchor`. |
| **Pillar 3 — Latent Post-Quantum Defense** | Pure-C reference **NIST FIPS 204 `ML-DSA-65` (Dilithium3)** (`1,952 B` public key, `4,032 B` secret key, `3,309 B` signature) backed by Korsh Core's `GetStrongRandBytes` CSPRNG (`KORSH-PQ-V1` domain separation). Live immediately via `getnewpqkey`, `listpqkeys`, `signpqmessage`, `verifypqmessage`, and `commitpqidentity`. |
| **MTP Inactivity Time-Decay** | Inside `DarkGravityWaveMultiAlgo` (activates at block **`152,000`**): if any PoW algorithm goes idle for more than **`600s`** (10 min) measured via main-chain `GetMedianTimePast()` while other algorithms keep producing blocks, its target doubles (difficulty halves) every **`300s`** (5 min), capped cleanly at `powLimit` to neutralize hit-and-run hashrate spikes. |

---

## Prebuilt Releases (`v0.1.0`)

Download official binaries and verify their SHA-256 hashes from [GitHub Releases](https://github.com/Korsh-Dev/Korsh-Code-Mainnet/releases/tag/v0.1.0):

| Platform | Package | Contents |
| :--- | :--- | :--- |
| **Windows x64 (UCRT64 + Qt5)** | `korsh-0.1.0-win64.zip` | `korsh-qt.exe`, `korshd.exe`, `korsh-cli.exe`, `korsh-tx.exe`, `korsh-wallet.exe`, `korsh-util.exe`, Qt5 runtime DLLs |
| **Linux x86_64** | `korsh-0.1.0-x86_64-linux-gnu.tar.gz` | `korshd`, `korsh-cli`, `korsh-tx`, `korsh-wallet`, `korsh-util` |
| **Checksums** | `SHA256SUMS.txt` | Official SHA-256 digests for all release archives |

```bash
# Verify downloaded archive on Linux / macOS
sha256sum -c SHA256SUMS.txt --ignore-missing
```

```powershell
# Verify downloaded archive on Windows PowerShell
Get-FileHash .\korsh-0.1.0-win64.zip -Algorithm SHA256
```

---

## Network Specifications

| Parameter | Specification |
| :--- | :--- |
| **Protocol / Ticker** | Korsh (**KSH**) |
| **Current Release** | **v0.1.0** (`/Korsh Core:0.1.0/`, protocol `70240`) |
| **Consensus Model** | Multi-Algo PoW (`YesPower` + `SHA-256d` + `X11`) + Deterministic DIP-3 Masternodes |
| **Multi-Algo Activation (`v0.0.7`)** | Mainnet block **`120,500`** (`-testactivationheight=multialgo@N` on regtest) |
| **Sovereign L1 Hard Fork (`v0.1.0`)** | Mainnet block **`152,000`** (Testnet block `10`; `-testactivationheight=sovereignl1@N` on regtest) |
| **Block Target Time** | 60 seconds (1 minute) |
| **Initial Block Subsidy** | **2 KSH** (70% PoW miner / 30% Masternodes) |
| **Halving Interval** | 2,500,000 blocks |
| **Maximum Supply Cap** | **10,000,000 KSH** (asymptotic: 5M era 1 → 7.5M era 2 → 8.75M era 3) |
| **Regular Masternode Collateral** | **1,500 KSH** |
| **Evo Masternode Collateral** | **7,500 KSH** (reserved for future height-based activation) |
| **Difficulty Retarget** | Independent 20-block `DarkGravityWaveMultiAlgo` per algorithm + MTP Inactivity Time-Decay |
| **Chainwork Weighting** | Normalized `GetBlockProof` (`YesPower = 1x`, `X11 = >> 10`, `SHA-256d = >> 20`) |
| **Default P2P / RPC Ports** | P2P `9777` · RPC `9776` |

---

## Genesis Block

```text
Timestamp Phrase: "In honor of my uncle Satoshi Nakamoto"
Unix Timestamp (nTime): 1789885960 (September 20, 2026)
Nonce (nNonce): 26429
Difficulty (nBits): 0x1e3fffff
Genesis Reward: 2 KSH

Genesis Hash:
000017ec1f2f978429db70495ec7653aedca360e5f251bfe2a780ae5e731d7eb

Merkle Root:
1dd60dd52dda0fd4b6912baca209aa327ae8b4825a23415b0a4356585897d073
```

---

## Multi-Algo Proof-of-Work (`YesPower` + `SHA-256d` + `X11`)

Block headers encode the PoW algorithm in `nVersion` bits `9–11` (`VERSION_ALGO_MASK = 0x0E00`):

| Algo ID | Name (`pow_algo`) | `nVersion` Bits | Hardware Class | Mainnet Initial Floor (`nBits`) |
| :--- | :--- | :--- | :--- | :--- |
| `0` | **`yespower`** *(default)* | `0x0000` | CPU (`YesPower 1.0, N=256, r=8`) | Preserves pre-fork difficulty |
| `1` | **`sha256d`** | `0x0200` | GPU / ASIC SHA-256 | `0x1c0fffff` (~diff 16) |
| `2` | **`x11`** | `0x0400` | GPU / ASIC X11 (11 SPH rounds) | `0x1d00ffff` (diff 1) |

### YesPower 1.0 (`N=256, r=8`) L2 Cache Footprint

Korsh uses **YesPower 1.0 (`N=256, r=8`, no personalization)** so each thread requires ~256 KB + ~100 KB S-boxes, fitting inside standard CPU L2 cache and keeping CPU mining accessible on consumer desktops, laptops, and ARM devices. Miners compiled for `r=32` produce blocks rejected by consensus.

### Mining RPC Examples

```bash
korsh-cli createwallet mining
ADDR=$(korsh-cli getnewaddress)

# Direct RPC block generation (YesPower, SHA-256d, or X11)
korsh-cli generatetoaddress 1 "$ADDR" 1000000 "yespower"
korsh-cli generatetoaddress 1 "$ADDR" 1000000 "sha256d"
korsh-cli generatetoaddress 1 "$ADDR" 1000000 "x11"

# Block templates for Stratum / external miners
korsh-cli getblocktemplate '{"rules":["segwit"],"algo":"yespower"}'
korsh-cli getblocktemplate '{"rules":["segwit"],"algo":"sha256d"}'
korsh-cli getblocktemplate '{"rules":["segwit"],"algo":"x11"}'
```

---

## Building from Source

### Ubuntu / Debian / WSL2

Install system dependencies and a modern Rust `stable` toolchain (required by `Cargo.lock` v4):

```bash
sudo apt-get update
sudo apt-get install -y build-essential libtool autotools-dev automake pkg-config \
    bsdmainutils python3 libssl-dev libevent-dev libboost-dev \
    libdb++-dev libsqlite3-dev libzmq3-dev libgmp-dev libsodium-dev \
    qtbase5-dev qttools5-dev qttools5-dev-tools libqrencode-dev dos2unix

curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs | sh -s -- -y
source "$HOME/.cargo/env"
```

Clone, configure, and build:

```bash
git clone https://github.com/Korsh-Dev/Korsh-Code-Mainnet.git
cd Korsh-Code-Mainnet
./autogen.sh

# Full build with Qt5 GUI wallet (use --without-gui for headless nodes)
./configure --with-gui=qt5 --disable-bench --disable-fuzz-binary --with-incompatible-bdb
make -j$(nproc)
```

Compiled binaries are placed in `src/` (`korshd`, `korsh-cli`, `korsh-tx`, `korsh-wallet`, `korsh-util`) and `src/qt/korsh-qt`. See [INSTALL.md](INSTALL.md) for quick-build notes and [.github/workflows/build-windows-msys2.yml](.github/workflows/build-windows-msys2.yml) for the native Windows MSYS2 UCRT64 build pipeline.

### Running Tests

```bash
# Sovereign L1 + Multi-Algo Time-Decay unit tests
./src/test/test_dash --run_test=pow_tests,sovereign_l1_tests
```

---

## Running a Full Node

Create `~/.korshcore/korsh.conf`:

```ini
server=1
daemon=1
listen=1
maxconnections=64

rpcuser=your_rpc_username
rpcpassword=your_strong_rpc_password
rpcport=9776
rpcallowip=127.0.0.1
```

Start the daemon:

```bash
./src/korshd -daemon
./src/korsh-cli getblockchaininfo
```

---

## Security & Contributing

- **Security disclosures:** See [SECURITY.md](SECURITY.md) or email `security@korsh.org`.
- **Contributions:** See [CONTRIBUTING.md](CONTRIBUTING.md).
- **License:** Korsh Core is released under the **MIT License**. See [COPYING](COPYING).
