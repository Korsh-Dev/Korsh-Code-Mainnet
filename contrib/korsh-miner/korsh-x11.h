#ifndef BITCOIN_KORSH_MINER_KORSH_X11_H
#define BITCOIN_KORSH_MINER_KORSH_X11_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Opaque pre-hashed Blake-512 state for header bytes 0..63 (computed once per job). */
typedef struct {
    unsigned char opaque[256];
    uint8_t tail16[16];
} korsh_x11_ctx_t;

void korsh_x11_prepare(korsh_x11_ctx_t *ctx, const uint8_t header[80]);
void korsh_x11_nonce(const korsh_x11_ctx_t *ctx, uint32_t nonce_le, uint8_t out[32]);
void korsh_x11_hash80(const uint8_t header[80], uint8_t out[32]);

#ifdef __cplusplus
}
#endif

#endif /* BITCOIN_KORSH_MINER_KORSH_X11_H */
