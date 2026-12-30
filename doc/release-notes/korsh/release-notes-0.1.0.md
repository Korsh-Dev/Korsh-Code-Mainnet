# Korsh Core v0.1.0 — Sovereign L1 Release Notes

## Mandatory Upgrade Notice (Block `#152,000`)

All full nodes, miners, pools, and DIP-3 Masternodes **must upgrade** from `v0.0.7` to **`v0.1.0`** before Mainnet Block **`#152,000`**.
Nodes running `v0.1.0` remain 100% P2P- and wallet-compatible with `v0.0.7` through Block `#151,999`.

## Highlights

1. **Mandatory Multi-Algo Cooperation & Anti-51% Defense (Activates at Block `#152,000`):**
   - Enforces a maximum of **3 consecutive blocks** (`N = 3`) per PoW algorithm (`YesPower`, `SHA-256d`, `X11`), forcing multi-algorithm cooperation and neutralizing single-algorithm 51% attacks.
   - Includes a hardened **Chain-Halt Escape Valve (`T = 900s`)** checking both `GetBlockTime()` and `GetMedianTimePast()`.

2. **MTP-Based Multi-Algo Inactivity Time-Decay (Activates at Block `#152,000`):**
   - Protects `YesPower`, `SHA-256d`, and `X11` against hit-and-run difficulty spikes inside `DarkGravityWaveMultiAlgo`.
   - After `600s` (10 min) of inactivity measured via `GetMedianTimePast()`, target doubles (difficulty halves) every `300s` (5 min), capped cleanly at `powLimit` with explicit step bounds (`<= 256`).

3. **Immutable L1 On-Chain Audit Engine — `OP_RETURN v1` (Live Immediately, No Fork):**
   - Canonical binary `KSH1 v1` schema (`42..80B`, fits within standard `83B MAX_OP_RETURN_RELAY`).
   - Native RPCs: `createauditanchor`, `verifyauditanchor`, `decodeauditanchor`.

4. **Latent Post-Quantum Defense — NIST FIPS 204 `ML-DSA-65` (Live Immediately, Opt-In):**
   - Pure C reference implementation of **ML-DSA-65 (Dilithium3)** (`pk = 1952B`, `sk = 4032B`, `sig = 3309B`) backed by `GetStrongRandBytes` and domain separator `"KORSH-PQ-V1"`.
   - Native RPCs: `getnewpqkey`, `listpqkeys`, `signpqmessage`, `verifypqmessage`, `commitpqidentity` (`OP_RETURN v1 Type 0x04`).
