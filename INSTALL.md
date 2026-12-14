See [doc/build-\*.md](/doc)

## Quick Build Guide (Ubuntu / Debian — Korsh Core v0.0.7 Multi-Algo)

### 1. System & Qt5 Dependencies
```bash
sudo apt-get update
sudo apt-get install -y \
  build-essential libtool autotools-dev automake pkg-config bsdmainutils python3 \
  libevent-dev libboost-dev libsqlite3-dev libdb++-dev libzmq3-dev libssl-dev libgmp-dev \
  qtbase5-dev qttools5-dev qttools5-dev-tools libqrencode-dev
```

### 2. Rust Toolchain (required for `Cargo.lock` v4 / Shield crate)
```bash
curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs | sh -s -- -y
source "$HOME/.cargo/env"
```

### 3. Configure & Compile (`korshd`, `korsh-cli`, `korsh-qt`)
```bash
./autogen.sh
./configure --with-gui=qt5 --disable-bench --disable-fuzz-binary --with-incompatible-bdb
make -j$(nproc)
```
*(For headless server nodes without GUI, pass `--without-gui` instead of `--with-gui=qt5`.)*

### 4. Multi-Algo Hard Fork (`v0.0.7`)
- **Mainnet activation height:** Block `120500`
- **Supported PoW algorithms:** `yespower` (default / historical, algo 0), `sha256d` (algo 1), `x11` (algo 2)
- **RPC mining:** `getblocktemplate '{"rules":["segwit"],"algo":"sha256d"}'` / `generatetoaddress <n> <addr> <maxtries> <algo>`
