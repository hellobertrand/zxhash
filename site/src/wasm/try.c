// SPDX-License-Identifier: BSD-3-Clause
/*
 * zxhash - Fast non-cryptographic hash
 *
 * Copyright (c) Bertrand Lebonnois.
 */
// The hasher of the landing page: zxhash.h as a WebAssembly module, without a C library.
// build.mjs compiles it to assets/zxhash.wasm, and assets/try.js calls it.

#include "zxhash.h"

/* Clang calls __multi3 for 64x64 -> 128-bit products, and there is no compiler runtime to provide
 * it. The empty asm keeps Clang from seeing such a product here too: it would call itself. */
__int128 __multi3(__int128 a, __int128 b) {
    const uint64_t x = (uint64_t)a, y = (uint64_t)b;
    const uint64_t x0 = (uint32_t)x, x1 = x >> 32, y0 = (uint32_t)y, y1 = y >> 32;
    uint64_t low = x0 * y0, mid = x1 * y0;
    __asm__("" : "+r"(low), "+r"(mid));
    mid += low >> 32;
    const uint64_t mid2 = x0 * y1 + (uint32_t)mid;
    const uint64_t hi =
        x1 * y1 + (mid >> 32) + (mid2 >> 32) + (uint64_t)(a >> 64) * y + x * (uint64_t)(b >> 64);
    return (__int128)(((unsigned __int128)hi << 64) | (mid2 << 32) | (uint32_t)low);
}

#define EXPORT(name) __attribute__((export_name(#name)))

static zxh_state_t state;
static uint8_t input[256 * 1024];
static uint64_t result[3];

/* Where the page writes the next bytes, at most input_size() of them. */
EXPORT(input) uint8_t* get_input(void) { return input; }
EXPORT(input_size) size_t get_input_size(void) { return sizeof input; }

EXPORT(init) void init(uint64_t seed) { zxh_init(&state, seed); }
EXPORT(update) void update(size_t len) { zxh_update(&state, input, len); }

/* zxh32, zxh64, and the high half of zxh128 (its low half is zxh64). */
EXPORT(digest) const uint64_t* digest(void) {
    const zxh128_t h = zxh_digest128(&state);
    result[0] = zxh_digest32(&state);
    result[1] = h.lo;
    result[2] = h.hi;
    return result;
}
