# Korsh Core v0.1.1 — Mandatory Sovereign L1 Hard Fork Release Notes

## Overview

**Korsh Core v0.1.1** is a **mandatory consensus upgrade** for all Mainnet nodes, mining pools, solo miners, exchanges, block explorers, and Masternode operators.

- **Activation Height:** **`140,500`** *(updated from `152,000` to provide a focused ~3-day upgrade window from block `136,132`)*
- **Subversion:** `/Korsh Core:0.1.1/`
- **All nodes MUST upgrade before block `140,500`** to remain on the canonical Korsh Sovereign L1 chain.

---

## Key Changes in v0.1.1

### 1. Consensus & Sovereign L1 Hard Fork (`Height 140,500`)
- **`nMultiAlgoMaxConsecutiveHeight = 140500`:** Activates Sovereign L1 Multi-Algo cooperation (maximum `3` consecutive blocks per algorithm across YesPower, SHA-256d, and X11, with a `900s` Chain-Halt Escape Valve) and MTP-based Multi-Algo Inactivity Time-Decay (`600s` grace, `300s` halving).
- Zero impact on pre-fork blocks `< 140,500`.

### 2. Mining Pool & `getblocktemplate` Escape Valve Hardening (`src/rpc/mining.cpp`)
- `getblocktemplate` now exposes `algo`, `algo_consecutive_blocks`, `algo_max_consecutive`, and `algo_escape_valve_until`, and raises `mintime` to the exact Escape Valve boundary when an algorithm reaches its 3-block cap.
- Prevents pools and miners from wasting hashpower on blocks that would be rejected with `bad-algo-consecutive`.

### 3. Post-Quantum Wallet Keystore Hardening (`src/wallet/rpc/sovereign.cpp`)
- POSIX PQ keystore writes (`pq_keys_<wallet>.json`) now create temporary files directly with `0600` permissions via `open(..., O_WRONLY|O_CREAT|O_TRUNC, S_IRUSR|S_IWUSR)` and explicitly verify `::fsync(fd)` before atomic `rename`.
- Cleanses sensitive serialized and hex key buffers (`memory_cleanse`) across both normal and exception paths.

---

## Verification Summary
- **C++ Unit Tests (`test_dash --run_test=sovereign_l1_tests`):** PASS (`0` errors).
- **Functional E2E (`feature_sovereign_l1.py`):** PASS (Pillars 1, 2, 3, GBT Escape Valve, Time-Decay).
- **3-Node P2P Fork Simulation (`v0.1.1-A`, `v0.1.1-B` vs `v0.1.0-OLD`):** PASS (`100%` consensus across fork boundary & Time-Decay; illegal 4th consecutive block rejected).
- **Isolated Testnet Node (`-testnet`):** PASS (`/Korsh Core:0.1.1/`, ML-DSA-65 sign/verify, `0600` keystore perms).
