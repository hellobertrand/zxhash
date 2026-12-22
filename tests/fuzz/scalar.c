// SPDX-License-Identifier: BSD-3-Clause
/*
 * zxhash - Fast non-cryptographic checksum
 *
 * Copyright (c) Bertrand Lebonnois and contributors.
 */

/* The scalar backend, for fuzz_zxhash.c to compare with: one file holds one backend. */
#define ZXH_SCALAR
#include "zxhash.h"

void scalar128(const uint8_t* p, size_t len, uint64_t seed, uint64_t out[2]);

void scalar128(const uint8_t* p, size_t len, uint64_t seed, uint64_t out[2]) {
    const zxh128_t h = zxh128(p, len, seed);
    out[0] = h.lo;
    out[1] = h.hi;
}
