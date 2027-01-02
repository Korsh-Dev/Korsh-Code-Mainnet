#!/usr/bin/env python3
"""
End-to-End Regtest Verification Suite for Korsh Core v0.1.0 Sovereign L1:
- Phase A (No-Fork): Pillar 2 (OP_RETURN v1) + Pillar 3 (NIST FIPS 204 ML-DSA-65 PQ Wallet)
- Phase B (Hard Fork): Pillar 1 (Anti-51% N=3 consecutive algo cap + T=900s Escape Valve)
"""
import json
import shutil
import subprocess
import tempfile
import time

KORSHD = "/home/ubuntu/Korsh-Code-Mainnet/src/korshd"
CLI = "/home/ubuntu/Korsh-Code-Mainnet/src/korsh-cli"


def rpc(datadir, *args):
    cmd = [CLI, "-regtest", f"-datadir={datadir}"] + [str(a) for a in args]
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        raise RuntimeError(f"RPC failed ({' '.join(str(x) for x in args)}): {res.stderr.strip()}")
    out = res.stdout.strip()
    try:
        return json.loads(out)
    except Exception:
        return out


def rpc_expect_fail(datadir, *args):
    cmd = [CLI, "-regtest", f"-datadir={datadir}"] + [str(a) for a in args]
    res = subprocess.run(cmd, capture_output=True, text=True)
    return res.returncode, res.stderr.strip()


def mine_algo_block(datadir, addr, algo_name):
    # generatetoaddress on Korsh supports optional algo parameter? Let's test or use generateblock / getblocktemplate
    return rpc(datadir, "generatetoaddress", 1, addr, 1000000, algo_name)


def main():
    datadir = tempfile.mkdtemp(prefix="korsh_sovereign_regtest_")
    proc = None
    try:
        proc = subprocess.Popen(
            [
                KORSHD,
                "-regtest",
                f"-datadir={datadir}",
                "-server=1",
                "-txindex=1",
                "-listen=0",
                "-fallbackfee=0.0001",
                "-testactivationheight=sovereignl1@20",
                "-deprecatedrpc=generatetoaddress",
            ],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.PIPE,
            text=True,
        )

        # Wait for RPC ready
        for _ in range(40):
            try:
                rpc(datadir, "getblockcount")
                break
            except Exception:
                time.sleep(0.5)
        else:
            raise RuntimeError("korshd regtest failed to start")

        rpc(datadir, "createwallet", "sovereign_test")
        addr = rpc(datadir, "getnewaddress")

        # Mine 105 initial blocks alternating algorithms so Pillar 1 (height >= 20) is satisfied & coins mature!
        # Let's check if generatetoaddress accepts algo param, otherwise test directly
        algos = ["yespower", "sha256d", "x11"]
        for i in range(105):
            algo = algos[i % 3]
            rpc(datadir, "generatetoaddress", 1, addr, 1000000, algo)

        height = rpc(datadir, "getblockcount")
        bal = rpc(datadir, "getbalance")
        print(f"[SETUP] Height={height}, Mature Balance={bal} KSH")
        assert height == 105
        assert float(bal) > 5.0

        # ── PHASE A · PILLAR 2: OP_RETURN v1 Audit Anchor Engine ──────────────
        test_hash = "8f3cefccdb075bb487f090e9811ac067d655f53c80c07b72ff6a08a3372bcd75"
        meta_hex = "6b6f7273682d706f722d7631"  # "korsh-por-v1"
        anc = rpc(datadir, "createauditanchor", "por", test_hash, 7, meta_hex)
        print(f"[PILLAR 2] createauditanchor -> txid={anc['txid']} bytes={anc['payload_bytes']}")
        assert anc["type"] == "por"
        assert anc["hash"] == test_hash
        assert anc["sequence"] == 7
        assert anc["payload_bytes"] <= 80

        # Decode directly from payload_hex
        dec = rpc(datadir, "decodeauditanchor", anc["payload_hex"])
        assert dec["valid"] is True
        assert dec["magic"] == "KSH1"
        assert dec["version"] == 1
        assert dec["metadata_utf8"] == "korsh-por-v1"

        # Mine 1 block to confirm on-chain and verify via verifyauditanchor
        rpc(datadir, "generatetoaddress", 1, addr, 1000000, "yespower")
        ver = rpc(datadir, "verifyauditanchor", anc["txid"])
        print(f"[PILLAR 2] verifyauditanchor -> valid={ver['valid']} confs={ver['confirmations']} height={ver['height']}")
        assert ver["valid"] is True
        assert ver["confirmations"] >= 1
        assert ver["hash"] == test_hash
        assert ver["metadata_utf8"] == "korsh-por-v1"

        # ── PHASE A · PILLAR 3: NIST FIPS 204 ML-DSA-65 PQ Wallet ─────────────
        pq = rpc(datadir, "getnewpqkey", "treasury-pq-01")
        print(f"[PILLAR 3] getnewpqkey -> pq_id={pq['pq_id']} algo={pq['algorithm']} pk_bytes={pq['pubkey_bytes']}")
        assert pq["pubkey_bytes"] == 1952
        assert pq["pq_id"].startswith("pq1_")

        pq_list = rpc(datadir, "listpqkeys")
        assert len(pq_list) == 1
        assert pq_list[0]["pq_id"] == pq["pq_id"]
        assert "seckey_hex" not in pq_list[0]  # Never expose private key!

        sig_res = rpc(datadir, "signpqmessage", pq["pq_id"], "Korsh Sovereign L1 Genesis Proof")
        print(f"[PILLAR 3] signpqmessage -> sig_bytes={sig_res['signature_bytes']}")
        assert sig_res["signature_bytes"] == 3309

        v_ok = rpc(datadir, "verifypqmessage", pq["pubkey_hex"], sig_res["signature_hex"], "Korsh Sovereign L1 Genesis Proof")
        v_bad = rpc(datadir, "verifypqmessage", pq["pubkey_hex"], sig_res["signature_hex"], "Tampered Message")
        assert v_ok["valid"] is True
        assert v_bad["valid"] is False
        print(f"[PILLAR 3] verifypqmessage -> valid={v_ok['valid']}, tampered={v_bad['valid']}")

        # Commit PQ identity on-chain via OP_RETURN v1 Type 0x04
        pq_tx = rpc(datadir, "commitpqidentity", pq["pq_id"], 1)
        rpc(datadir, "generatetoaddress", 1, addr, 1000000, "sha256d")
        pq_ver = rpc(datadir, "verifyauditanchor", pq_tx["txid"])
        assert pq_ver["valid"] is True
        assert pq_ver["type"] == "pqcommit"
        assert pq_ver["type_code"] == 4
        assert pq_ver["hash"] == pq["commitment_sha256"]
        assert pq_ver["confirmations"] >= 1
        print(f"[PILLAR 3] commitpqidentity -> txid={pq_tx['txid']} type={pq_ver['type']} confs={pq_ver['confirmations']}")

        # ── PHASE B · PILLAR 1: Anti-51% N=3 Cap + T=900s Escape Valve ───────
        # Sync mocktime to current chain tip + 60s
        tip_hash = rpc(datadir, "getbestblockhash")
        tip_hdr = rpc(datadir, "getblockheader", tip_hash)
        now_t = int(tip_hdr["time"]) + 60
        rpc(datadir, "setmocktime", now_t)

        # Reset streak with 1 yespower block
        rpc(datadir, "generatetoaddress", 1, addr, 1000000, "yespower")

        # Mine 3 consecutive sha256d blocks (1, 2, 3 -> all MUST succeed)
        for k in range(1, 4):
            now_t += 60
            rpc(datadir, "setmocktime", now_t)
            rpc(datadir, "generatetoaddress", 1, addr, 1000000, "sha256d")
        print("[PILLAR 1] 3 consecutive sha256d blocks ACCEPTED (N=3 limit reached)")

        # Verify getblocktemplate refuses capped algo early (zero wasted pool work) while allowing other algos
        rc_gbt, err_gbt = rpc_expect_fail(datadir, "getblocktemplate", '{"rules":["segwit"],"algo":"sha256d"}')
        assert rc_gbt != 0 and "bad-algo-consecutive" in err_gbt, f"Expected bad-algo-consecutive from GBT, got: {err_gbt}"
        gbt_other = rpc(datadir, "getblocktemplate", '{"rules":["segwit"],"algo":"x11"}')
        assert gbt_other["algo"] == "x11"
        assert gbt_other["algo_consecutive_blocks"] == 0
        assert gbt_other["algo_max_consecutive"] == 3
        assert gbt_other["algo_escape_valve_until"] == 0
        print("[PILLAR 1 GBT] Capped algo GBT rejected early (bad-algo-consecutive); cooperating algo (x11) GBT ACCEPTED")

        # Attempt 4th consecutive sha256d block only +60s later -> MUST BE REJECTED!
        now_t += 60
        rpc(datadir, "setmocktime", now_t)
        rc, err_msg = rpc_expect_fail(datadir, "generatetoaddress", 1, addr, 1000000, "sha256d")
        assert rc != 0, "4th consecutive sha256d block should have been REJECTED!"
        print(f"[PILLAR 1] 4th consecutive sha256d block REJECTED as expected ({err_msg[:90]})")

        # Cooperation: 1 x11 block immediately ACCEPTED and resets streak!
        rpc(datadir, "generatetoaddress", 1, addr, 1000000, "x11")
        print("[PILLAR 1] Cooperation block (x11) ACCEPTED -> streak reset")

        # Now mine 2 more x11 blocks (total 3 consecutive x11)
        for _ in range(2):
            now_t += 60
            rpc(datadir, "setmocktime", now_t)
            rpc(datadir, "generatetoaddress", 1, addr, 1000000, "x11")

        # Advance mocktime by +960s (> 900s Escape Valve T=900s for both tip and MTP!)
        now_t += 960
        rpc(datadir, "setmocktime", now_t)
        gbt_ev = rpc(datadir, "getblocktemplate", '{"rules":["segwit"],"algo":"x11"}')
        assert gbt_ev["algo"] == "x11"
        assert gbt_ev["algo_consecutive_blocks"] == 3
        assert gbt_ev["algo_max_consecutive"] == 3
        assert gbt_ev["algo_escape_valve_until"] > 0
        assert gbt_ev["mintime"] >= gbt_ev["algo_escape_valve_until"]
        print(f"[PILLAR 1 GBT] Escape Valve active GBT verified (mintime={gbt_ev['mintime']}, escape_valve_until={gbt_ev['algo_escape_valve_until']})")
        rpc(datadir, "generatetoaddress", 1, addr, 1000000, "x11")
        print("[PILLAR 1] Chain-Halt Escape Valve (T=900s) -> 4th x11 emergency block ACCEPTED!")

        # ── PHASE B · TIME-DECAY: X11 Inactivity While YesPower/SHA-256d Keep Mining ──
        # Keep X11 idle for 18 blocks (18 * 60s = 1080s > 600s grace + 300s halving) while YesPower/SHA-256d mine
        for j in range(18):
            now_t += 60
            rpc(datadir, "setmocktime", now_t)
            rpc(datadir, "generatetoaddress", 1, addr, 1000000, "yespower" if j % 2 == 0 else "sha256d")
        now_t += 60
        rpc(datadir, "setmocktime", now_t)
        x11_recovered = rpc(datadir, "generatetoaddress", 1, addr, 1000000, "x11")
        assert len(x11_recovered) == 1
        print("[TIME-DECAY] X11 resumed cleanly after 1080s idle while YesPower/SHA-256d mined 18 blocks")

        print("\n=== ALL SOVEREIGN L1 REGTEST CHECKS PASSED (PILLARS 1, 2, 3 + TIME-DECAY) ===")
    finally:
        if proc is not None:
            try:
                rpc(datadir, "stop")
            except Exception:
                proc.terminate()
            proc.wait(timeout=15)
        shutil.rmtree(datadir, ignore_errors=True)


if __name__ == "__main__":
    main()
