#include "korsh-x11.h"

#include <crypto/x11/sph_blake.h>
#include <crypto/x11/sph_bmw.h>
#include <crypto/x11/sph_groestl.h>
#include <crypto/x11/sph_jh.h>
#include <crypto/x11/sph_keccak.h>
#include <crypto/x11/sph_skein.h>
#include <crypto/x11/sph_luffa.h>
#include <crypto/x11/sph_cubehash.h>
#include <crypto/x11/sph_shavite.h>
#include <crypto/x11/sph_simd.h>
#include <crypto/x11/sph_echo.h>

#include <cstring>

static_assert(sizeof(sph_blake512_context) <= 256, "korsh_x11_ctx_t opaque buffer too small");

extern "C" {

void korsh_x11_prepare(korsh_x11_ctx_t *ctx, const uint8_t header[80])
{
    sph_blake512_context blake;
    sph_blake512_init(&blake);
    sph_blake512(&blake, header, 64);
    std::memcpy(ctx->opaque, &blake, sizeof(blake));
    std::memcpy(ctx->tail16, header + 64, 16);
}

static inline void korsh_x11_finish_from_blake(const uint8_t h0[64], uint8_t out[32])
{
    uint8_t hA[64], hB[64];

    sph_bmw512_context ctx_bmw;
    sph_bmw512_init(&ctx_bmw);
    sph_bmw512(&ctx_bmw, h0, 64);
    sph_bmw512_close(&ctx_bmw, hA);

    sph_groestl512_context ctx_groestl;
    sph_groestl512_init(&ctx_groestl);
    sph_groestl512(&ctx_groestl, hA, 64);
    sph_groestl512_close(&ctx_groestl, hB);

    sph_skein512_context ctx_skein;
    sph_skein512_init(&ctx_skein);
    sph_skein512(&ctx_skein, hB, 64);
    sph_skein512_close(&ctx_skein, hA);

    sph_jh512_context ctx_jh;
    sph_jh512_init(&ctx_jh);
    sph_jh512(&ctx_jh, hA, 64);
    sph_jh512_close(&ctx_jh, hB);

    sph_keccak512_context ctx_keccak;
    sph_keccak512_init(&ctx_keccak);
    sph_keccak512(&ctx_keccak, hB, 64);
    sph_keccak512_close(&ctx_keccak, hA);

    sph_luffa512_context ctx_luffa;
    sph_luffa512_init(&ctx_luffa);
    sph_luffa512(&ctx_luffa, hA, 64);
    sph_luffa512_close(&ctx_luffa, hB);

    sph_cubehash512_context ctx_cubehash;
    sph_cubehash512_init(&ctx_cubehash);
    sph_cubehash512(&ctx_cubehash, hB, 64);
    sph_cubehash512_close(&ctx_cubehash, hA);

    sph_shavite512_context ctx_shavite;
    sph_shavite512_init(&ctx_shavite);
    sph_shavite512(&ctx_shavite, hA, 64);
    sph_shavite512_close(&ctx_shavite, hB);

    sph_simd512_context ctx_simd;
    sph_simd512_init(&ctx_simd);
    sph_simd512(&ctx_simd, hB, 64);
    sph_simd512_close(&ctx_simd, hA);

    sph_echo512_context ctx_echo;
    sph_echo512_init(&ctx_echo);
    sph_echo512(&ctx_echo, hA, 64);
    sph_echo512_close(&ctx_echo, hB);

    std::memcpy(out, hB, 32);
}

void korsh_x11_nonce(const korsh_x11_ctx_t *ctx, uint32_t nonce_le, uint8_t out[32])
{
    sph_blake512_context blake;
    std::memcpy(&blake, ctx->opaque, sizeof(blake));
    uint8_t tail[16];
    std::memcpy(tail, ctx->tail16, 12);
    tail[12] = (uint8_t)(nonce_le & 0xffu);
    tail[13] = (uint8_t)((nonce_le >> 8) & 0xffu);
    tail[14] = (uint8_t)((nonce_le >> 16) & 0xffu);
    tail[15] = (uint8_t)((nonce_le >> 24) & 0xffu);
    uint8_t h0[64];
    sph_blake512(&blake, tail, 16);
    sph_blake512_close(&blake, h0);
    korsh_x11_finish_from_blake(h0, out);
}

void korsh_x11_hash80(const uint8_t header[80], uint8_t out[32])
{
    sph_blake512_context blake;
    uint8_t h0[64];
    sph_blake512_init(&blake);
    sph_blake512(&blake, header, 80);
    sph_blake512_close(&blake, h0);
    korsh_x11_finish_from_blake(h0, out);
}

} // extern "C"
