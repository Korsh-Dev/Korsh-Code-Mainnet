#ifndef RANDOMBYTES_H
#define RANDOMBYTES_H

#include <stddef.h>
#include <stdint.h>

/* Namespace Dilithium RNG hook to avoid colliding with libsodium's randombytes() during static linking */
#define randombytes korsh_pq_randombytes
void korsh_pq_randombytes(uint8_t *out, size_t outlen);

#endif