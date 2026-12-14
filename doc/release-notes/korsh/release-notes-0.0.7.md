# Korsh Core v0.0.7 — Multi-Algo Hard Fork

Korsh Core v0.0.7 introduces Multi-Algorithm Proof-of-Work support on Mainnet, expanding mining beyond YesPower to include SHA-256d and X11 with independent per-algorithm difficulty adjustment.

## Consensus & Activation

- **Mainnet Activation Height:** Block `120,500` (mandatory upgrade before activation).
- **Supported Algorithms:**
  - `yespower` (`ALGO_YESPOWER = 0`, primary/historical algorithm — original `yespower-opt` preserved untouched)
  - `sha256d` (`ALGO_SHA256D = 1`, ASIC/GPU-friendly)
  - `x11` (`ALGO_X11 = 2`, 11-round SPH hash chain)
- **Independent Difficulty Adjustment:** `DarkGravityWaveMultiAlgo` adjusts difficulty independently per algorithm while preserving YesPower difficulty continuity across the fork boundary.
- **Anti-Instamine Protection:** Safe initial difficulty floors (`nMultiAlgoInitialBits`) for SHA-256d and X11 at fork activation.
- **Normalized Chainwork:** `GetBlockProof` normalizes per-algorithm work contributions (`SHA-256d >> 20`, `X11 >> 10`) to maintain fair chain-weight balance across all three algorithms.

## RPC & Wallet Compatibility

- Added optional `algo` parameter (`yespower`, `sha256d`, `x11`) to `getblocktemplate`, `generatetoaddress`, and `getmininginfo` (pre-fork non-YesPower requests are cleanly rejected).
- Added `pow_algo` field to `getblock` and `getblockheader`.
- **Windows Berkeley DB 6.2 Compatibility:** Windows releases retain Berkeley DB 6.2 (`libdb_cxx-6.2`) so existing `v0.0.6` / `v0.0.6.1` Windows wallets open directly without conversion.
