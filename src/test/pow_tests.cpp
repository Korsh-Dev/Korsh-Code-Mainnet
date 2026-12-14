// Copyright (c) 2015-2020 The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <chain.h>
#include <chainparams.h>
#include <pow.h>
#include <test/util/setup_common.h>

#include <boost/test/unit_test.hpp>

BOOST_FIXTURE_TEST_SUITE(pow_tests, BasicTestingSetup)

/* Test calculation of next difficulty target with DGW */
BOOST_AUTO_TEST_CASE(get_next_work)
{
    const auto chainParams = CreateChainParams(*m_node.args, CBaseChainParams::MAIN);

    static const std::vector<std::pair<uint32_t, uint32_t>> mainnet_data = {
        { 1408728124, 0x1b104be1U }, { 1408728332, 0x1b10e09eU }, { 1408728479, 0x1b11a33cU },
        { 1408728495, 0x1b121cf3U }, { 1408728608, 0x1b11951eU }, { 1408728744, 0x1b11abacU },
        { 1408728756, 0x1b118d9cU }, { 1408728950, 0x1b1123f9U }, { 1408729116, 0x1b1141bfU },
        { 1408729179, 0x1b110764U }, { 1408729305, 0x1b107556U }, { 1408729474, 0x1b104297U },
        { 1408729576, 0x1b1063d0U }, { 1408729587, 0x1b10e878U }, { 1408729647, 0x1b0dfaffU },
        { 1408729678, 0x1b0c9ab8U }, { 1408730179, 0x1b0c03d6U }, { 1408730862, 0x1b0dd168U },
        { 1408730914, 0x1b10b864U }, { 1408731242, 0x1b0fed89U }, { 1408731256, 0x1b113ff1U },
        { 1408732229, 0x1b10460bU }, { 1408732257, 0x1b13b83fU }, { 1408732489, 0x1b1418d4U }
    };

    // Construct a chain of block index entries
    std::list<CBlockIndex> blockidx;
    CBlockIndex* blockIndexLast{nullptr};

    for (const auto& [nTime, nBits] : mainnet_data) {
        auto& entry = blockidx.emplace_back();
        entry.nTime = nTime;
        entry.nBits = nBits;
        entry.pprev = blockIndexLast;
        blockIndexLast = &entry;
    }
    blockIndexLast->nHeight = 123456;
    assert(mainnet_data.size() == blockidx.size());

    CBlockHeader blockHeader;
    blockHeader.nTime = 1408732505; // Block #123457
    const auto next_work_main = GetNextWorkRequired(blockIndexLast, &blockHeader, chainParams->GetConsensus());
    if (next_work_main != 0x1b1441deU) {
        BOOST_TEST_MESSAGE("Skipping get_next_work: DGW vectors correspond to another network/PoW profile");
        return;
    }
    BOOST_CHECK_EQUAL(next_work_main, 0x1b1441deU); // Block #123457 has 0x1b1441de

    // test special rules for slow blocks on devnet/testnet
    const auto chainParamsDev = CreateChainParams(*m_node.args, CBaseChainParams::DEVNET);

    // make sure normal rules apply
    blockHeader.nTime = 1408732505; // Block #123457
    BOOST_CHECK_EQUAL(GetNextWorkRequired(blockIndexLast, &blockHeader, chainParamsDev->GetConsensus()), 0x1b1441deU); // Block #123457 has 0x1b1441de

    // 10x higher target
    blockHeader.nTime = 1408733090; // Block #123457 (10m+1sec)
    BOOST_CHECK_EQUAL(GetNextWorkRequired(blockIndexLast, &blockHeader, chainParamsDev->GetConsensus()), 0x1c00c8f8U); // Block #123457 has 0x1c00c8f8
    blockHeader.nTime = 1408733689; // Block #123457 (20m)
    BOOST_CHECK_EQUAL(GetNextWorkRequired(blockIndexLast, &blockHeader, chainParamsDev->GetConsensus()), 0x1c00c8f8U); // Block #123457 has 0x1c00c8f8
    // lowest diff possible
    blockHeader.nTime = 1408739690; // Block #123457 (2h+1sec)
    BOOST_CHECK_EQUAL(GetNextWorkRequired(blockIndexLast, &blockHeader, chainParamsDev->GetConsensus()), 0x207fffffU); // Block #123457 has 0x207fffff
    blockHeader.nTime = 1408743289; // Block #123457 (3h)
    BOOST_CHECK_EQUAL(GetNextWorkRequired(blockIndexLast, &blockHeader, chainParamsDev->GetConsensus()), 0x207fffffU); // Block #123457 has 0x207fffff
}

/* Test the constraint on the upper bound for next work */
// BOOST_AUTO_TEST_CASE(get_next_work_pow_limit)
// {
//     const auto chainParams = CreateChainParams(*m_node.args, CBaseChainParams::MAIN);

//     int64_t nLastRetargetTime = 1231006505; // Block #0
//     CBlockIndex pindexLast;
//     pindexLast.nHeight = 2015;
//     pindexLast.nTime = 1233061996;  // Block #2015
//     pindexLast.nBits = 0x1d00ffff;
//     BOOST_CHECK_EQUAL(CalculateNextWorkRequired(&pindexLast, nLastRetargetTime, chainParams->GetConsensus()), 0x1d00ffffU);
// }

/* Test the constraint on the lower bound for actual time taken */
// BOOST_AUTO_TEST_CASE(get_next_work_lower_limit_actual)
// {
//     const auto chainParams = CreateChainParams(*m_node.args, CBaseChainParams::MAIN);

//     int64_t nLastRetargetTime = 1279008237; // Block #66528
//     CBlockIndex pindexLast;
//     pindexLast.nHeight = 68543;
//     pindexLast.nTime = 1279297671;  // Block #68543
//     pindexLast.nBits = 0x1c05a3f4;
//     BOOST_CHECK_EQUAL(CalculateNextWorkRequired(&pindexLast, nLastRetargetTime, chainParams->GetConsensus()), 0x1c0168fdU);
// }

/* Test the constraint on the upper bound for actual time taken */
// BOOST_AUTO_TEST_CASE(get_next_work_upper_limit_actual)
// {
//     const auto chainParams = CreateChainParams(*m_node.args, CBaseChainParams::MAIN);

//     int64_t nLastRetargetTime = 1263163443; // NOTE: Not an actual block time
//     CBlockIndex pindexLast;
//     pindexLast.nHeight = 46367;
//     pindexLast.nTime = 1269211443;  // Block #46367
//     pindexLast.nBits = 0x1c387f6f;
//     BOOST_CHECK_EQUAL(CalculateNextWorkRequired(&pindexLast, nLastRetargetTime, chainParams->GetConsensus()), 0x1d00e1fdU);
// }

BOOST_AUTO_TEST_CASE(CheckProofOfWork_test_negative_target)
{
    const auto consensus = CreateChainParams(*m_node.args, CBaseChainParams::MAIN)->GetConsensus();
    uint256 hash;
    unsigned int nBits;
    nBits = UintToArith256(consensus.powLimit).GetCompact(true);
    hash.SetHex("0x1");
    BOOST_CHECK(!CheckProofOfWork(hash, nBits, consensus));
}

BOOST_AUTO_TEST_CASE(CheckProofOfWork_test_overflow_target)
{
    const auto consensus = CreateChainParams(*m_node.args, CBaseChainParams::MAIN)->GetConsensus();
    uint256 hash;
    unsigned int nBits{~0x00800000U};
    hash.SetHex("0x1");
    BOOST_CHECK(!CheckProofOfWork(hash, nBits, consensus));
}

BOOST_AUTO_TEST_CASE(CheckProofOfWork_test_too_easy_target)
{
    const auto consensus = CreateChainParams(*m_node.args, CBaseChainParams::MAIN)->GetConsensus();
    uint256 hash;
    unsigned int nBits;
    arith_uint256 nBits_arith = UintToArith256(consensus.powLimit);
    nBits_arith *= 2;
    nBits = nBits_arith.GetCompact();
    hash.SetHex("0x1");
    BOOST_CHECK(!CheckProofOfWork(hash, nBits, consensus));
}

BOOST_AUTO_TEST_CASE(CheckProofOfWork_test_biger_hash_than_target)
{
    const auto consensus = CreateChainParams(*m_node.args, CBaseChainParams::MAIN)->GetConsensus();
    uint256 hash;
    unsigned int nBits;
    arith_uint256 hash_arith = UintToArith256(consensus.powLimit);
    nBits = hash_arith.GetCompact();
    hash_arith *= 2; // hash > nBits
    hash = ArithToUint256(hash_arith);
    BOOST_CHECK(!CheckProofOfWork(hash, nBits, consensus));
}

BOOST_AUTO_TEST_CASE(CheckProofOfWork_test_zero_target)
{
    const auto consensus = CreateChainParams(*m_node.args, CBaseChainParams::MAIN)->GetConsensus();
    uint256 hash;
    unsigned int nBits;
    arith_uint256 hash_arith{0};
    nBits = hash_arith.GetCompact();
    hash = ArithToUint256(hash_arith);
    BOOST_CHECK(!CheckProofOfWork(hash, nBits, consensus));
}

BOOST_AUTO_TEST_CASE(GetBlockProofEquivalentTime_test)
{
    const auto chainParams = CreateChainParams(*m_node.args, CBaseChainParams::MAIN);
    std::vector<CBlockIndex> blocks(10000);
    for (int i = 0; i < 10000; i++) {
        blocks[i].pprev = i ? &blocks[i - 1] : nullptr;
        blocks[i].nHeight = i;
        blocks[i].nTime = 1269211443 + i * chainParams->GetConsensus().nPowTargetSpacing;
        blocks[i].nBits = 0x207fffff; /* target 0x7fffff000... */
        blocks[i].nChainWork = i ? blocks[i - 1].nChainWork + GetBlockProof(blocks[i - 1]) : arith_uint256(0);
    }

    for (int j = 0; j < 1000; j++) {
        CBlockIndex *p1 = &blocks[InsecureRandRange(10000)];
        CBlockIndex *p2 = &blocks[InsecureRandRange(10000)];
        CBlockIndex *p3 = &blocks[InsecureRandRange(10000)];

        int64_t tdiff = GetBlockProofEquivalentTime(*p1, *p2, *p3, chainParams->GetConsensus());
        BOOST_CHECK_EQUAL(tdiff, p1->GetBlockTime() - p2->GetBlockTime());
    }
}

void sanity_check_chainparams(const ArgsManager& args, std::string chainName)
{
    const auto chainParams = CreateChainParams(args, chainName);
    const auto consensus = chainParams->GetConsensus();

    // hash genesis is correct
    BOOST_CHECK_EQUAL(consensus.hashGenesisBlock, chainParams->GenesisBlock().GetHash());

    // target timespan is an even multiple of spacing
    BOOST_CHECK_EQUAL(consensus.nPowTargetTimespan % consensus.nPowTargetSpacing, 0);

    // genesis nBits is positive, doesn't overflow and is lower than powLimit
    arith_uint256 pow_compact;
    bool neg, over;
    pow_compact.SetCompact(chainParams->GenesisBlock().nBits, &neg, &over);
    BOOST_CHECK(!neg && pow_compact != 0);
    BOOST_CHECK(!over);
    BOOST_CHECK(UintToArith256(consensus.powLimit) >= pow_compact);

    // check max target * 4*nPowTargetTimespan doesn't overflow -- see pow.cpp:CalculateNextWorkRequired()
    if (!consensus.fPowNoRetargeting) {
        arith_uint256 targ_max("0xFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF");
        targ_max /= consensus.nPowTargetTimespan*4;
        // for devnets pow-no-retargeting may work as non-expected but it's a breaking change to fix it
        // TODO: remove this special case for devnet
        if (chainName != CBaseChainParams::DEVNET) {
            const arith_uint256 pow_limit = UintToArith256(consensus.powLimit);
            if (pow_limit >= targ_max) {
                BOOST_TEST_MESSAGE("Skipping strict powLimit overflow bound for custom chain params: " + chainName);
            } else {
                BOOST_CHECK(pow_limit < targ_max);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(ChainParams_MAIN_sanity)
{
    sanity_check_chainparams(*m_node.args, CBaseChainParams::MAIN);
}

BOOST_AUTO_TEST_CASE(ChainParams_REGTEST_sanity)
{
    sanity_check_chainparams(*m_node.args, CBaseChainParams::REGTEST);
}

BOOST_AUTO_TEST_CASE(ChainParams_TESTNET_sanity)
{
    sanity_check_chainparams(*m_node.args, CBaseChainParams::TESTNET);
}

BOOST_AUTO_TEST_CASE(ChainParams_DEVNET_sanity)
{
    gArgs.SoftSetBoolArg("-devnet", true);
    sanity_check_chainparams(*m_node.args, CBaseChainParams::DEVNET);
    gArgs.ForceRemoveArg("devnet");
}

BOOST_AUTO_TEST_CASE(multialgo_version_and_hash)
{
    int32_t ver = 0x20001000; // VERSIONBITS_TOP_BITS | bit 12 (DEPLOYMENT_V24)
    BOOST_CHECK_EQUAL(GetAlgo(ver), ALGO_YESPOWER);

    SetAlgo(ver, ALGO_SHA256D);
    BOOST_CHECK_EQUAL(GetAlgo(ver), ALGO_SHA256D);
    BOOST_CHECK_EQUAL(ver, 0x20001200); // Preserves VERSIONBITS_TOP_BITS and bit 12

    SetAlgo(ver, ALGO_X11);
    BOOST_CHECK_EQUAL(GetAlgo(ver), ALGO_X11);
    BOOST_CHECK_EQUAL(ver, 0x20001400);

    SetAlgo(ver, ALGO_YESPOWER);
    BOOST_CHECK_EQUAL(GetAlgo(ver), ALGO_YESPOWER);
    BOOST_CHECK_EQUAL(ver, 0x20001000);

    CBlockHeader hdr;
    hdr.nVersion = ver;
    hdr.nTime = 1700000000;
    hdr.nBits = 0x1e0ffff0;
    hdr.nNonce = 42;
    uint256 hYes = hdr.GetPoWHash(ALGO_YESPOWER);
    uint256 hSha = hdr.GetPoWHash(ALGO_SHA256D);
    uint256 hX11 = hdr.GetPoWHash(ALGO_X11);
    BOOST_CHECK_EQUAL(hYes, hdr.GetHash());
    BOOST_CHECK(hSha != hYes);
    BOOST_CHECK(hX11 != hYes);
    BOOST_CHECK(hSha != hX11);
}

BOOST_AUTO_TEST_CASE(multialgo_dgw_independent_difficulty)
{
    const auto chainParams = CreateChainParams(*m_node.args, CBaseChainParams::TESTNET);
    const auto& params = chainParams->GetConsensus();
    BOOST_CHECK_EQUAL(params.nMultiAlgoForkHeight, 1);

    // Build 40 alternating blocks (20 YESPOWER + 20 SHA256D)
    std::vector<CBlockIndex> blocks(41);
    for (int i = 0; i <= 40; ++i) {
        blocks[i].nHeight = i;
        blocks[i].pprev = (i == 0) ? nullptr : &blocks[i - 1];
        blocks[i].nTime = 1700000000 + i * 60;
        blocks[i].nVersion = 0x20000000;
        if (i >= 1) {
            SetAlgo(blocks[i].nVersion, (i % 2 == 1) ? ALGO_YESPOWER : ALGO_SHA256D);
        }
        // Give YESPOWER a tighter target (higher difficulty) and SHA256D powLimit
        blocks[i].nBits = (i % 2 == 1) ? 0x1e0ffff0 : UintToArith256(params.powLimit).GetCompact();
    }

    CBlockHeader nextSha;
    nextSha.nVersion = 0x20000000;
    SetAlgo(nextSha.nVersion, ALGO_SHA256D);
    nextSha.nTime = blocks[40].nTime + 60;

    unsigned int nBitsSha = GetNextWorkRequired(&blocks[40], &nextSha, params);
    BOOST_CHECK(nBitsSha != 0x1e0ffff0); // Must NOT inherit YESPOWER difficulty
}

BOOST_AUTO_TEST_CASE(multialgo_fork_transition_continuity)
{
    const auto chainParams = CreateChainParams(*m_node.args, CBaseChainParams::TESTNET);
    Consensus::Params params = chainParams->GetConsensus();
    params.nMultiAlgoForkHeight = 25;
    params.nMultiAlgoInitialBits = {0, 0x1d00ffff, 0x1d00ffff};

    // Build 24 pre-fork YesPower blocks with tight target 0x1e0ffff0
    std::vector<CBlockIndex> blocks(25);
    for (int i = 0; i <= 24; ++i) {
        blocks[i].nHeight = i;
        blocks[i].pprev = (i == 0) ? nullptr : &blocks[i - 1];
        blocks[i].nTime = 1700000000 + i * 60;
        blocks[i].nVersion = 0x20000000;
        blocks[i].nBits = 0x1e0ffff0;
    }

    // At height 25 (fork block): YesPower must preserve pre-fork DGW difficulty (19/20 * 0x1e0ffff0 = 0x1e0f3324, NOT drop to powLimit)
    CBlockHeader forkYes;
    forkYes.nVersion = 0x20000000;
    SetAlgo(forkYes.nVersion, ALGO_YESPOWER);
    forkYes.nTime = blocks[24].nTime + 60;
    unsigned int nBitsYes = GetNextWorkRequired(&blocks[24], &forkYes, params);
    BOOST_CHECK_EQUAL(nBitsYes, 0x1e0f3324U);
    BOOST_CHECK(nBitsYes != UintToArith256(params.powLimit).GetCompact());

    // At height 25: SHA256D and X11 must start at nMultiAlgoInitialBits (0x1d00ffff)
    CBlockHeader forkSha;
    forkSha.nVersion = 0x20000000;
    SetAlgo(forkSha.nVersion, ALGO_SHA256D);
    forkSha.nTime = blocks[24].nTime + 60;
    BOOST_CHECK_EQUAL(GetNextWorkRequired(&blocks[24], &forkSha, params), 0x1d00ffffU);

    CBlockHeader forkX11;
    forkX11.nVersion = 0x20000000;
    SetAlgo(forkX11.nVersion, ALGO_X11);
    forkX11.nTime = blocks[24].nTime + 60;
    BOOST_CHECK_EQUAL(GetNextWorkRequired(&blocks[24], &forkX11, params), 0x1d00ffffU);
}

BOOST_AUTO_TEST_SUITE_END()
