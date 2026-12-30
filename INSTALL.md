See [doc/build-\*.md](doc/) and [doc/release-notes/korsh/release-notes-0.1.0.md](doc/release-notes/korsh/release-notes-0.1.0.md).

## Quick Build Guide (Ubuntu / Debian — Korsh Core v0.1.0 Sovereign L1)

### 1. System & Qt5 Dependencies

```bash
sudo apt-get update
sudo apt-get install -y \
  build-essential libtool autotools-dev automake pkg-config bsdmainutils python3 \
  libevent-dev libboost-dev libsqlite3-dev libdb++-dev libzmq3-dev libssl-dev \
  libgmp-dev libsodium-dev qtbase5-dev qttools5-dev qttools5-dev-tools libqrencode-dev
```

### 2. Rust Toolchain (required for `Cargo.lock` v4 / Shield crate)

```bash
curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs | sh -s -- -y
source "$HOME/.cargo/env"
```

### 3. Configure & Compile (`korshd`, `korsh-cli`, `korsh-tx`, `korsh-wallet`, `korsh-util`, `korsh-qt`)

```bash
./autogen.sh
./configure --with-gui=qt5 --disable-bench --disable-fuzz-binary --with-incompatible-bdb
make -j$(nproc)
```

*(For headless server nodes without GUI, pass `--without-gui` instead of `--with-gui=qt5`.)*

### 4. Verify Core Unit Tests

```bash
./src/test/test_dash --run_test=pow_tests,sovereign_l1_tests
```

### 5. Network Activation Heights (`v0.1.0`)

- **Multi-Algo PoW (`v0.0.7`):** Mainnet block `120,500` (`yespower`, `sha256d`, `x11`)
- **Sovereign L1 Hard Fork (`v0.1.0`):** Mainnet block **`152,000`** (Anti-51% `N=3` consecutive algo cap + `900s` Escape Valve + MTP Inactivity Time-Decay; Testnet block `10`; regtest override via `-testactivationheight=sovereignl1@N`)
- **Phase A RPCs (live immediately, no fork required):** `createauditanchor`, `verifyauditanchor`, `decodeauditanchor`, `getnewpqkey`, `listpqkeys`, `signpqmessage`, `verifypqmessage`, `commitpqidentity`
