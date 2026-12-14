# Korsh Core [KSH]

<p align="center">
  <img src="doc/korsh-logo.png" alt="Korsh (KSH)" width="150">
</p>

[![Release](https://img.shields.io/badge/release-v0.0.7-blue.svg)](https://github.com/Korsh-Dev/Korsh-Code-Mainnet/releases/tag/v0.0.7)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](https://opensource.org/licenses/MIT)

**Korsh Core** is the reference implementation of Korsh (KSH), a decentralized, peer-to-peer cryptocurrency focused on security, fast settlement, **Multi-Algorithm Proof-of-Work (`YesPower` + `SHA-256d` + `X11`)**, and community governance.


---

## Network Specifications

| Parameter | Specification |
| :--- | :--- |
| **Coin Name** | Korsh |
| **Ticker** | **KSH** |
| **Consensus Model** | **Multi-Algo Proof-of-Work (`YesPower` + `SHA-256d` + `X11` starting at block `120,500`)** with deterministic masternodes |
| **Multi-Algo Hard Fork (`v0.0.7`)** | Mainnet activation at block **`120,500`** (Testnet/Regtest at block `1`; overridable via `-testactivationheight=multialgo@N`) |
| **Block Time** | 60 seconds (1 minute) |
| **Initial Block Subsidy** | **2 KSH** (70% miner / 30% masternodes) |
| **Halving Interval** | 2,500,000 blocks |
| **Maximum Supply Cap** | 10,000,000 KSH |
| **Estimated Emission Schedule** | 5,000,000 KSH in era 1; 7,500,000 KSH in era 2; 8,750,000 KSH in era 3; asymptotically approaches 10,000,000 KSH |
| **Regular Masternode Collateral** | **1,500 KSH** |
| **Evo Masternode Collateral** | **7,500 KSH**, disabled initially and reserved for future activation by block height |
| **Masternode Payments** | 30% of the block subsidy; regular masternodes remain enabled |
| **Difficulty Retarget** | Independent per-algorithm `DarkGravityWaveMultiAlgo` (20-block window per algo, YesPower continuity across fork, anti-instamine initial floors on Mainnet) |
| **Chainwork Weighting** | Normalized `GetBlockProof` (`YesPower = 1x`, `X11 = >> 10`, `SHA-256d = >> 20`) |
| **Optional Services** | Quorums, InstantSend, ChainLocks, Dash Platform, governance, superblocks and Evo masternodes disabled initially; retained for future height-based activation |
| **Default P2P Port** | `9777` |
| **RPC Default Port** | `9776` |

---

## Genesis Block Details

The Korsh mainnet genesis block was mined with the final launch parameters:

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

The node verifies this genesis at startup and reports it as mainnet block 0.

---

## Building from Source

### 1. Prerequisites (Ubuntu / Debian / WSL2)

Install the required build tools, libraries, and Qt5 (for the graphical wallet `korsh-qt`):

```bash
sudo apt-get update
sudo apt-get install -y build-essential libtool autotools-dev automake pkg-config \
    bsdmainutils python3 libssl-dev libevent-dev libboost-dev \
    libdb++-dev libsqlite3-dev libzmq3-dev libgmp-dev libsodium-dev \
    qtbase5-dev qttools5-dev qttools5-dev-tools libqrencode-dev dos2unix
```

Install the **Rust `stable` toolchain** via `rustup` (required by `Cargo.lock` v4 — distro `apt` packages like Cargo 1.65 are too old):

```bash
curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs | sh -s -- -y
source "$HOME/.cargo/env"
```

### 2. Clone the Repository

```bash
git clone https://github.com/Korsh-Dev/Korsh-Code-Mainnet.git
cd Korsh-Code-Mainnet
```

### 3. Configure and Compile

```bash
# Generate configuration scripts
./autogen.sh

# Option A: Full build including Qt5 graphical wallet (korsh-qt + korshd + korsh-cli)
./configure --with-gui=qt5 --disable-bench --disable-fuzz-binary --with-incompatible-bdb

# Option B: Headless server build (korshd + korsh-cli only)
# ./configure --without-gui --disable-bench --disable-fuzz-binary --with-incompatible-bdb

# Build binaries using all CPU cores
make -j$(nproc)
```

The compiled binaries will be located in `src/`:
* `korshd` — Headless full node daemon
* `korsh-cli` — RPC command-line tool
* `korsh-tx` — Transaction creation tool
* `korsh-wallet` — Wallet tool
* `korsh-util` — Utility tool
* `korsh-qt` (in `src/qt/`) — Graphical wallet, when the build includes Qt

---

## Running a Korsh Node

### Basic Configuration (`korsh.conf`)

Create your data directory configuration file at `~/.korshcore/korsh.conf`:

```ini
# Network settings
server=1
daemon=1
listen=1
maxconnections=64

# RPC settings
rpcuser=your_rpc_username
rpcpassword=your_secure_password
rpcport=9776
rpcallowip=127.0.0.1
```

### Start the Daemon

```bash
./src/korshd -daemon
```

### Query Node Information

```bash
./src/korsh-cli getblockchaininfo
./src/korsh-cli getnetworkinfo
```

---

## Mining Korsh (Multi-Algo: YesPower + SHA-256d + X11)

Starting at Mainnet block **`120,500`** (`v0.0.7`), Korsh supports **3 Proof-of-Work algorithms** encoded in `nVersion` bits `9–11` (`VERSION_ALGO_MASK = 0x0E00`), each with its own independent 20-block `DarkGravityWaveMultiAlgo` difficulty window:

| Algo ID | Name (`pow_algo`) | `nVersion` Bits (`9–11`) | Target Hardware | Mainnet Initial Floor (`nBits`) |
| :--- | :--- | :--- | :--- | :--- |
| `0` | **`yespower`** *(default / historical)* | `0x0000` | CPU (`YesPower 1.0, N=256, r=8`) | Preserves pre-fork difficulty |
| `1` | **`sha256d`** | `0x0200` | GPU / ASIC SHA-256 | `0x1c0fffff` (~diff 16) |
| `2` | **`x11`** | `0x0400` | GPU / ASIC X11 (11 SPH rounds) | `0x1d00ffff` (diff 1) |

### YesPower (Algo 0) Cache Footprint

Korsh's primary CPU algorithm **YesPower 1.0** remains 100% preserved so that CPU mining stays practical on ordinary hardware — desktops, laptops, and mobile devices:

The memory a single hash needs is `128 * N * r` bytes plus roughly 100 KB of
S-boxes. Korsh runs **N = 256, r = 8**, the smallest configuration Yespower
accepts, which is what keeps it inside the cache of weak hardware:

| Parameter | Region per hash | Plus S-boxes |
|---|---|---|
| `N = 256, r = 32` (previous parameters) | 1 MB | ~100 KB |
| **`N = 256, r = 8` (current)** | **256 KB** | **~100 KB** |

This matters more than it looks: a 1 MB region does not fit in the 512 KB of L2
per core of, for example, an AMD EPYC 9554, so every hash ran from L3 there
(measured at ~2.05 kH/s per thread, scaling linearly with thread count). At
256 KB the region is served from L2 instead, which is what makes the chain
reachable for older CPUs and mobile devices.

Anyone mining Korsh must use a miner built for **YesPower 1.0, N=256, r=8 with
no personalisation**. A miner compiled for the previous r=32 parameters produces
blocks that the network rejects.

### Solo & Pool Mining RPCs

The node can mine any enabled algorithm directly via RPC (after `nMultiAlgoForkHeight`):

```bash
./src/korsh-cli createwallet mining
ADDR=$(./src/korsh-cli getnewaddress)

# Mine YesPower (default), SHA-256d, or X11 (post-fork)
./src/korsh-cli generatetoaddress 1 "$ADDR" 1000000 "yespower"
./src/korsh-cli generatetoaddress 1 "$ADDR" 1000000 "sha256d"
./src/korsh-cli generatetoaddress 1 "$ADDR" 1000000 "x11"

# External pool / GPU / ASIC miners via getblocktemplate
./src/korsh-cli getblocktemplate '{"rules":["segwit"],"algo":"sha256d"}'
./src/korsh-cli getblocktemplate '{"rules":["segwit"],"algo":"x11"}'
```

`getblock` and `getblockheader` also expose `"pow_algo"` (`"yespower"`, `"sha256d"`, or `"x11"`) for explorers and pools.

---

## License

Korsh Core is released under the terms of the **MIT license**. See [COPYING](COPYING) for more information or visit [https://opensource.org/licenses/MIT](https://opensource.org/licenses/MIT).
