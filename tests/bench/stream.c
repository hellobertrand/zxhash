// SPDX-License-Identifier: BSD-3-Clause
/*
 * zxhash - Fast non-cryptographic checksum
 *
 * Copyright (c) Bertrand Lebonnois and contributors.
 */

/* The streaming functions timed by bench.c, which says why they are apart. `total` bytes are
 * given in pieces of `size`. */
#include "zxhash.h"
#define XXH_INLINE_ALL
#include <xxhash.h>

uint64_t stream_zxh(const uint8_t* p, size_t total, size_t size);
uint64_t stream_xxh3(const uint8_t* p, size_t total, size_t size);

uint64_t stream_zxh(const uint8_t* p, size_t total, size_t size) {
    zxh_state_t st;
    size_t i;
    zxh_init(&st, 0);
    for (i = 0; i < total; i += size) zxh_update(&st, p + i, size);
    return zxh_digest64(&st);
}
uint64_t stream_xxh3(const uint8_t* p, size_t total, size_t size) {
    XXH3_state_t st;
    size_t i;
    XXH3_64bits_reset(&st);
    for (i = 0; i < total; i += size) XXH3_64bits_update(&st, p + i, size);
    return XXH3_64bits_digest(&st);
}
