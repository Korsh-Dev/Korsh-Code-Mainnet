#ifndef BITCOIN_KORSH_MINER_KORSH_SHA256D_H
#define BITCOIN_KORSH_MINER_KORSH_SHA256D_H

#include <stdint.h>
#include <string.h>

/*
 * Midstate-cached double SHA-256 (SHA-256d) optimized for 80-byte block headers.
 * Bytes 0..63 are hashed once per job into a 32-byte midstate, cutting per-nonce
 * SHA-256 block compressions from 3 down to 2 (+50% throughput).
 */

static const uint32_t KORSH_SHA256_K[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

static inline uint32_t korsh_rotr32(uint32_t x, unsigned n)
{
    return (x >> n) | (x << (32u - n));
}

static inline uint32_t korsh_be32(const uint8_t *p)
{
    uint32_t v;
    memcpy(&v, p, 4);
    return __builtin_bswap32(v);
}

static inline void korsh_sha256_transform(uint32_t state[8], const uint32_t w_in[16])
{
    uint32_t w[64];
    for (int i = 0; i < 16; i++) w[i] = w_in[i];
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = korsh_rotr32(w[i - 15], 7) ^ korsh_rotr32(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = korsh_rotr32(w[i - 2], 17) ^ korsh_rotr32(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
    uint32_t e = state[4], f = state[5], g = state[6], h = state[7];

    for (int i = 0; i < 64; i++) {
        uint32_t S1 = korsh_rotr32(e, 6) ^ korsh_rotr32(e, 11) ^ korsh_rotr32(e, 25);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t t1 = h + S1 + ch + KORSH_SHA256_K[i] + w[i];
        uint32_t S0 = korsh_rotr32(a, 2) ^ korsh_rotr32(a, 13) ^ korsh_rotr32(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = S0 + maj;

        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }

    state[0] += a; state[1] += b; state[2] += c; state[3] += d;
    state[4] += e; state[5] += f; state[6] += g; state[7] += h;
}

typedef struct {
    uint32_t midstate[8];
    uint32_t tail_w[16]; /* bytes 64..75 + nonce slot [3] + padding + 640-bit length */
} korsh_sha256d_ctx_t;

static inline void korsh_sha256d_prepare(korsh_sha256d_ctx_t *ctx, const uint8_t header[80])
{
    ctx->midstate[0] = 0x6a09e667u; ctx->midstate[1] = 0xbb67ae85u;
    ctx->midstate[2] = 0x3c6ef372u; ctx->midstate[3] = 0xa54ff53au;
    ctx->midstate[4] = 0x510e527fu; ctx->midstate[5] = 0x9b05688cu;
    ctx->midstate[6] = 0x1f83d9abu; ctx->midstate[7] = 0x5be0cd19u;

    uint32_t w0[16];
    for (int i = 0; i < 16; i++) w0[i] = korsh_be32(header + i * 4);
    korsh_sha256_transform(ctx->midstate, w0);

    memset(ctx->tail_w, 0, sizeof(ctx->tail_w));
    ctx->tail_w[0] = korsh_be32(header + 64);
    ctx->tail_w[1] = korsh_be32(header + 68);
    ctx->tail_w[2] = korsh_be32(header + 72);
    ctx->tail_w[3] = 0; /* nonce (byte-swapped LE->BE per iteration) */
    ctx->tail_w[4] = 0x80000000u;
    ctx->tail_w[15] = 640u; /* 80 bytes * 8 bits */
}

static inline void korsh_sha256d_nonce(const korsh_sha256d_ctx_t * __restrict ctx, uint32_t nonce_le, uint8_t out[32])
{
    uint32_t st1[8];
    memcpy(st1, ctx->midstate, sizeof(st1));

    uint32_t w1[16];
    memcpy(w1, ctx->tail_w, sizeof(w1));
    w1[3] = __builtin_bswap32(nonce_le);
    korsh_sha256_transform(st1, w1);

    uint32_t st2[8] = {
        0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
    };
    uint32_t w2[16] = {
        st1[0], st1[1], st1[2], st1[3], st1[4], st1[5], st1[6], st1[7],
        0x80000000u, 0, 0, 0, 0, 0, 0, 256u
    };
    korsh_sha256_transform(st2, w2);

    for (int i = 0; i < 8; i++) {
        uint32_t be = __builtin_bswap32(st2[i]);
        memcpy(out + i * 4, &be, 4);
    }
}

#endif /* BITCOIN_KORSH_MINER_KORSH_SHA256D_H */
