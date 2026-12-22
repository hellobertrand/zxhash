// SPDX-License-Identifier: BSD-3-Clause
/*
 * zxhash - Fast non-cryptographic checksum
 *
 * Copyright (c) Bertrand Lebonnois and contributors.
 */

/* libFuzzer target: the SIMD backend, the scalar one and the streaming functions must agree on
 * any data, any seed and any way to cut the data.
 * Input: seed (8 bytes), number of cuts (1 byte), size of each piece (2 bytes), data. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "zxhash.h"

void scalar128(const uint8_t* p, size_t len, uint64_t seed, uint64_t out[2]);
int LLVMFuzzerTestOneInput(const uint8_t* in, size_t size);

static void expect(int ok, const char* what, size_t len) {
    if (ok) return;
    fprintf(stderr, "MISMATCH: %s, %zu bytes\n", what, len);
    abort();
}

/* From an allocation of the exact size, for the sanitizer to see any access outside. */
static void feed(zxh_state_t* st, const uint8_t* p, size_t len) {
    uint8_t* const m = (uint8_t*)malloc(len ? len : 1);
    if (!m) exit(0);
    if (len) memcpy(m, p, len);
    zxh_update(st, len ? m : NULL, len);
    free(m);
}

int LLVMFuzzerTestOneInput(const uint8_t* in, size_t size) {
    const uint8_t *cuts, *p;
    uint64_t seed = 0, ref[2];
    size_t ncuts, len, i, at = 0;
    zxh128_t h;
    zxh_state_t st;

    if (size < 9) return 0;
    for (i = 0; i < 8; i++) seed = (seed << 8) | in[i];
    ncuts = in[8];
    if (ncuts > (size - 9) / 2) ncuts = (size - 9) / 2;
    cuts = in + 9;
    p = cuts + 2 * ncuts;
    len = size - 9 - 2 * ncuts;

    scalar128(p, len, seed, ref);
    h = zxh128(p, len, seed);
    expect(h.lo == ref[0] && h.hi == ref[1], "zxh128, scalar", len);
    expect(zxh64(p, len, seed) == ref[0], "zxh64, scalar", len);
    expect(zxh32(p, len, seed) == (uint32_t)(ref[0] ^ (ref[0] >> 32)), "zxh32, scalar", len);

    zxh_init(&st, seed);
    for (i = 0; i < ncuts; i++) {
        size_t n = cuts[2 * i] | (size_t)cuts[2 * i + 1] << 8;
        if (n > len - at) n = len - at;
        feed(&st, p + at, n);
        at += n;
        expect(zxh_digest64(&st) == zxh64(p, at, seed), "zxh_digest64 on the way", at);
    }
    feed(&st, p + at, len - at);
    h = zxh_digest128(&st);
    expect(h.lo == ref[0] && h.hi == ref[1], "zxh_digest128", len);
    expect(zxh_digest32(&st) == (uint32_t)(ref[0] ^ (ref[0] >> 32)), "zxh_digest32", len);
    return 0;
}
