// Copyright (c) 2009-2010 Satoshi Nakamoto
// Copyright (c) 2009-2015 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <pow.h>

#include <arith_uint256.h>
#include <chain.h>
#include <primitives/block.h>
#include <uint256.h>

#include <math.h>

unsigned int static KimotoGravityWell(const CBlockIndex* pindexLast, const Consensus::Params& params, int64_t nTargetSpacing) {
    const CBlockIndex *BlockLastSolved = pindexLast;
    const CBlockIndex *BlockReading = pindexLast;
    uint64_t PastBlocksMass = 0;
    int64_t PastRateActualSeconds = 0;
    int64_t PastRateTargetSeconds = 0;
    double PastRateAdjustmentRatio = double(1);
    arith_uint256 PastDifficultyAverage;
    arith_uint256 PastDifficultyAveragePrev;
    double EventHorizonDeviation;
    double EventHorizonDeviationFast;
    double EventHorizonDeviationSlow;

    uint64_t pastSecondsMin = params.nPowTargetTimespan * 0.025;
    uint64_t pastSecondsMax = params.nPowTargetTimespan * 7;
    uint64_t PastBlocksMin = pastSecondsMin / nTargetSpacing;
    uint64_t PastBlocksMax = pastSecondsMax / nTargetSpacing;

    if (BlockLastSolved == nullptr || BlockLastSolved->nHeight == 0 || (uint64_t)BlockLastSolved->nHeight < PastBlocksMin) { return UintToArith256(params.powLimit).GetCompact(); }

    for (unsigned int i = 1; BlockReading && BlockReading->nHeight > 0; i++) {
        if (PastBlocksMax > 0 && i > PastBlocksMax) { break; }
        PastBlocksMass++;

        PastDifficultyAverage.SetCompact(BlockReading->nBits);
        if (i > 1) {
            // handle negative arith_uint256
            if(PastDifficultyAverage >= PastDifficultyAveragePrev)
                PastDifficultyAverage = ((PastDifficultyAverage - PastDifficultyAveragePrev) / i) + PastDifficultyAveragePrev;
            else
                PastDifficultyAverage = PastDifficultyAveragePrev - ((PastDifficultyAveragePrev - PastDifficultyAverage) / i);
        }
        PastDifficultyAveragePrev = PastDifficultyAverage;

        PastRateActualSeconds = BlockLastSolved->GetBlockTime() - BlockReading->GetBlockTime();
        PastRateTargetSeconds = nTargetSpacing * PastBlocksMass;
        PastRateAdjustmentRatio = double(1);
        if (PastRateActualSeconds < 0) { PastRateActualSeconds = 0; }
        if (PastRateActualSeconds != 0 && PastRateTargetSeconds != 0) {
            PastRateAdjustmentRatio = double(PastRateTargetSeconds) / double(PastRateActualSeconds);
        }
        EventHorizonDeviation = 1 + (0.7084 * pow((double(PastBlocksMass)/double(28.2)), -1.228));
        EventHorizonDeviationFast = EventHorizonDeviation;
        EventHorizonDeviationSlow = 1 / EventHorizonDeviation;

        if (PastBlocksMass >= PastBlocksMin) {
                if ((PastRateAdjustmentRatio <= EventHorizonDeviationSlow) || (PastRateAdjustmentRatio >= EventHorizonDeviationFast))
                { assert(BlockReading); break; }
        }
        if (BlockReading->pprev == nullptr) { assert(BlockReading); break; }
        BlockReading = BlockReading->pprev;
    }

    arith_uint256 bnNew(PastDifficultyAverage);
    if (PastRateActualSeconds != 0 && PastRateTargetSeconds != 0) {
        bnNew *= PastRateActualSeconds;
        bnNew /= PastRateTargetSeconds;
    }

    if (bnNew > UintToArith256(params.powLimit)) {
        bnNew = UintToArith256(params.powLimit);
    }

    return bnNew.GetCompact();
}

unsigned int static DarkGravityWave(const CBlockIndex* pindexLast, const Consensus::Params& params, int64_t nTargetSpacing) {
    /* current difficulty formula, korsh - DarkGravity v3, written by Evan Duffield - evan@korsh.org */
    const arith_uint256 bnPowLimit = UintToArith256(params.powLimit);
    int64_t nPastBlocks = 20;

    // make sure we have at least (nPastBlocks + 1) blocks, otherwise just return powLimit
    if (!pindexLast || pindexLast->nHeight < nPastBlocks) {
        return bnPowLimit.GetCompact();
    }

    const CBlockIndex *pindex = pindexLast;
    arith_uint256 bnPastTargetAvg;

    for (unsigned int nCountBlocks = 1; nCountBlocks <= nPastBlocks; nCountBlocks++) {
        arith_uint256 bnTarget = arith_uint256().SetCompact(pindex->nBits);
        if (nCountBlocks == 1) {
            bnPastTargetAvg = bnTarget;
        } else {
            // NOTE: that's not an average really...
            bnPastTargetAvg = (bnPastTargetAvg * nCountBlocks + bnTarget) / (nCountBlocks + 1);
        }

        if(nCountBlocks != nPastBlocks) {
            assert(pindex->pprev); // should never fail
            pindex = pindex->pprev;
        }
    }

    arith_uint256 bnNew(bnPastTargetAvg);

    int64_t nActualTimespan = pindexLast->GetBlockTime() - pindex->GetBlockTime();
    // NOTE: is this accurate? nActualTimespan counts it for (nPastBlocks - 1) blocks only...
    int64_t nTargetTimespan = nPastBlocks * nTargetSpacing;

    if (nActualTimespan < nTargetTimespan/3)
        nActualTimespan = nTargetTimespan/3;
    if (nActualTimespan > nTargetTimespan*3)
        nActualTimespan = nTargetTimespan*3;

    // Retarget
    bnNew *= nActualTimespan;
    bnNew /= nTargetTimespan;

    if (bnNew > bnPowLimit) {
        bnNew = bnPowLimit;
    }

    return bnNew.GetCompact();
}

unsigned int DarkGravityWaveMultiAlgo(const CBlockIndex* pindexLast, int algo, const Consensus::Params& params, int64_t nTargetSpacing) {
    const arith_uint256 bnPowLimit = UintToArith256(params.powLimit);
    const unsigned int nPastBlocks = 20;

    if (!pindexLast || algo < 0 || algo >= NUM_ALGOS) {
        return bnPowLimit.GetCompact();
    }

    // YesPower (algo 0) preserves difficulty continuity across the fork by walking into pre-fork blocks.
    const int minHeight = (algo == ALGO_YESPOWER) ? 1 : params.nMultiAlgoForkHeight;
    const CBlockIndex* pindex = pindexLast;
    const CBlockIndex* pindexNewest = nullptr;
    const CBlockIndex* pindexOldest = nullptr;
    arith_uint256 bnPastTargetAvg;
    unsigned int nCountBlocks = 0;
    int64_t nTargetTimespan = 0;

    while (pindex && pindex->nHeight >= minHeight && nCountBlocks < nPastBlocks) {
        const int blockAlgo = (pindex->nHeight >= params.nMultiAlgoForkHeight) ? GetAlgo(pindex->nVersion) : ALGO_YESPOWER;
        if (blockAlgo == algo) {
            nCountBlocks++;
            nTargetTimespan += (pindex->nHeight >= params.nMultiAlgoForkHeight) ? (nTargetSpacing * NUM_ALGOS) : nTargetSpacing;
            arith_uint256 bnTarget = arith_uint256().SetCompact(pindex->nBits);
            if (nCountBlocks == 1) {
                bnPastTargetAvg = bnTarget;
                pindexNewest = pindex;
            } else {
                bnPastTargetAvg = (bnPastTargetAvg * nCountBlocks + bnTarget) / (nCountBlocks + 1);
            }
            pindexOldest = pindex;
        }
        pindex = pindex->pprev;
    }

    arith_uint256 bnNew;
    if (nCountBlocks < nPastBlocks || !pindexNewest || !pindexOldest || nTargetTimespan <= 0) {
        if (params.nMultiAlgoInitialBits[algo] != 0) {
            bnNew.SetCompact(params.nMultiAlgoInitialBits[algo]);
        } else {
            return bnPowLimit.GetCompact();
        }
    } else {
        bnNew = bnPastTargetAvg;
        int64_t nActualTimespan = pindexNewest->GetBlockTime() - pindexOldest->GetBlockTime();

        if (nActualTimespan < nTargetTimespan / 3) {
            nActualTimespan = nTargetTimespan / 3;
        }
        if (nActualTimespan > nTargetTimespan * 3) {
            nActualTimespan = nTargetTimespan * 3;
        }

        bnNew *= nActualTimespan;
        bnNew /= nTargetTimespan;
    }

    // Korsh v0.1.0 Sovereign L1: MTP-based Multi-Algo Inactivity Time-Decay (anti-hit-and-run & anti-timestamp-spoofing)
    // Applies equally to YesPower, SHA-256d, and X11 once nNextHeight >= nMultiAlgoMaxConsecutiveHeight (152000 on mainnet).
    const int nNextHeight = pindexLast->nHeight + 1;
    if (nNextHeight >= params.nMultiAlgoMaxConsecutiveHeight &&
        pindexNewest != nullptr &&
        params.nMultiAlgoDecayGraceSeconds > 0 &&
        params.nMultiAlgoDecayHalvingSeconds > 0) {
        const int64_t nIdleSeconds = pindexLast->GetMedianTimePast() - pindexNewest->GetMedianTimePast();
        if (nIdleSeconds > params.nMultiAlgoDecayGraceSeconds) {
            if (bnNew == 0) bnNew = bnPowLimit;
            const int64_t nOverdue = nIdleSeconds - params.nMultiAlgoDecayGraceSeconds;
            const int64_t nFullSteps = std::min<int64_t>(nOverdue / params.nMultiAlgoDecayHalvingSeconds, 256);
            const int64_t nRemSec = nOverdue % params.nMultiAlgoDecayHalvingSeconds;

            for (int64_t step = 0; step < nFullSteps && bnNew < bnPowLimit; ++step) {
                if (bnNew > (bnPowLimit >> 1)) {
                    bnNew = bnPowLimit;
                    break;
                }
                bnNew <<= 1;
            }
            if (bnNew < bnPowLimit && nRemSec > 0) {
                const arith_uint256 bnDelta =
                    (bnNew / static_cast<uint32_t>(params.nMultiAlgoDecayHalvingSeconds)) *
                    static_cast<uint32_t>(nRemSec);
                if (bnPowLimit - bnNew <= bnDelta) {
                    bnNew = bnPowLimit;
                } else {
                    bnNew += bnDelta;
                }
            }
        }
    }

    if (bnNew > bnPowLimit) {
        bnNew = bnPowLimit;
    }

    return bnNew.GetCompact();
}

unsigned int GetNextWorkRequiredBTC(const CBlockIndex* pindexLast, const CBlockHeader *pblock, const Consensus::Params& params)
{
    assert(pindexLast != nullptr);
    const int nNextHeight = pindexLast->nHeight + 1;
    const int64_t nTargetSpacing = params.PowTargetSpacing(nNextHeight);
    unsigned int nProofOfWorkLimit = UintToArith256(params.powLimit).GetCompact();

    // Only change once per interval
    if ((pindexLast->nHeight+1) % params.DifficultyAdjustmentInterval() != 0)
    {
        if (params.fPowAllowMinDifficultyBlocks)
        {
            // Special difficulty rule for testnet:
            // If the new block's timestamp is more than 2* 2.5 minutes
            // then allow mining of a min-difficulty block.
            if (pblock->GetBlockTime() > pindexLast->GetBlockTime() + nTargetSpacing * 2)
                return nProofOfWorkLimit;
            else
            {
                // Return the last non-special-min-difficulty-rules-block
                const CBlockIndex* pindex = pindexLast;
                while (pindex->pprev && pindex->nHeight % params.DifficultyAdjustmentInterval() != 0 && pindex->nBits == nProofOfWorkLimit)
                    pindex = pindex->pprev;
                return pindex->nBits;
            }
        }
        return pindexLast->nBits;
    }

    // Go back by what we want to be 1 day worth of blocks
    int nHeightFirst = pindexLast->nHeight - (params.DifficultyAdjustmentInterval()-1);
    assert(nHeightFirst >= 0);
    const CBlockIndex* pindexFirst = pindexLast->GetAncestor(nHeightFirst);
    assert(pindexFirst);

   return CalculateNextWorkRequired(pindexLast, pindexFirst->GetBlockTime(), params);
}

unsigned int GetNextWorkRequired(const CBlockIndex* pindexLast, const CBlockHeader *pblock, const Consensus::Params& params)
{
    assert(pindexLast != nullptr);
    assert(pblock != nullptr);
    const int nNextHeight = pindexLast->nHeight + 1;
    const int64_t nTargetSpacing = params.PowTargetSpacing(nNextHeight);
    const arith_uint256 bnPowLimit = UintToArith256(params.powLimit);

    // this is only active on devnets
    if (pindexLast->nHeight < params.nMinimumDifficultyBlocks) {
        return bnPowLimit.GetCompact();
    }

    // Multi-Algo PoW (per-algorithm DarkGravityWave)
    if (nNextHeight >= params.nMultiAlgoForkHeight) {
        if (params.fPowNoRetargeting) {
            return bnPowLimit.GetCompact();
        }
        const int algo = GetAlgo(pblock->nVersion);
        if (algo >= NUM_ALGOS) {
            return bnPowLimit.GetCompact();
        }
        if (params.fPowAllowMinDifficultyBlocks && pblock->GetBlockTime() > pindexLast->GetBlockTime() + 2 * 60 * 60) {
            return bnPowLimit.GetCompact();
        }
        return DarkGravityWaveMultiAlgo(pindexLast, algo, params, nTargetSpacing);
    }

    // Korsh v0.0.5 hard fork: retargets at each 20-block boundary from nKSHv005ForkHeight.
    // Historical blocks below this height keep their block-by-block calculation to preserve the chain.
    if (nNextHeight >= params.nKSHv005ForkHeight) {
        if (nNextHeight % 20 != 0) {
            return pindexLast->nBits;
        }
    } else if (params.nPowTargetTimespan == 20 * 60 && nNextHeight % 20 != 0) {
        return pindexLast->nBits;
    }

    if (pindexLast->nHeight + 1 < params.nPowKGWHeight) {
        return GetNextWorkRequiredBTC(pindexLast, pblock, params);
    }

    // Note: GetNextWorkRequiredBTC has it's own special difficulty rule,
    // so we only apply this to post-KSH algos.
    if (params.fPowNoRetargeting) {
        return bnPowLimit.GetCompact();
    }

    if (params.fPowAllowMinDifficultyBlocks) {
        // recent block is more than 2 hours old
        if (pblock->GetBlockTime() > pindexLast->GetBlockTime() + 2 * 60 * 60) {
            return bnPowLimit.GetCompact();
        }
        // recent block is more than 10 minutes old
        if (pblock->GetBlockTime() > pindexLast->GetBlockTime() + nTargetSpacing * 4) {
            arith_uint256 bnNew = arith_uint256().SetCompact(pindexLast->nBits) * 10;
            if (bnNew > bnPowLimit) {
                return bnPowLimit.GetCompact();
            }
            return bnNew.GetCompact();
        }
    }

    if (pindexLast->nHeight + 1 < params.nPowDGWHeight) {
        return KimotoGravityWell(pindexLast, params, nTargetSpacing);
    }

    return DarkGravityWave(pindexLast, params, nTargetSpacing);
}

// for DIFF_BTC only!
unsigned int CalculateNextWorkRequired(const CBlockIndex* pindexLast, int64_t nFirstBlockTime, const Consensus::Params& params)
{
    if (params.fPowNoRetargeting)
        return pindexLast->nBits;

    // Limit adjustment step
    int64_t nActualTimespan = pindexLast->GetBlockTime() - nFirstBlockTime;
    if (nActualTimespan < params.nPowTargetTimespan/4)
        nActualTimespan = params.nPowTargetTimespan/4;
    if (nActualTimespan > params.nPowTargetTimespan*4)
        nActualTimespan = params.nPowTargetTimespan*4;

    // Retarget
    const arith_uint256 bnPowLimit = UintToArith256(params.powLimit);
    arith_uint256 bnNew;
    bnNew.SetCompact(pindexLast->nBits);
    bnNew *= nActualTimespan;
    bnNew /= params.nPowTargetTimespan;

    if (bnNew > bnPowLimit)
        bnNew = bnPowLimit;

    return bnNew.GetCompact();
}

bool CheckProofOfWork(uint256 hash, unsigned int nBits, const Consensus::Params& params)
{
    bool fNegative;
    bool fOverflow;
    arith_uint256 bnTarget;

    bnTarget.SetCompact(nBits, &fNegative, &fOverflow);

    // Check range
    if (fNegative || bnTarget == 0 || fOverflow || bnTarget > UintToArith256(params.powLimit))
        return false;

    // Check proof of work matches claimed amount
    if (UintToArith256(hash) > bnTarget)
        return false;

    return true;
}
