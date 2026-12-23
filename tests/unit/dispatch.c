/* SPDX-License-Identifier: BSD-3-Clause */
/*
 * zxhash - Fast non-cryptographic checksum
 *
 * Copyright (c) Bertrand Lebonnois.
 */

/* The dispatcher and each variant this CPU can run must give the results of zxhash.h as compiled
 * here, which test.c compares with the reference. */
#include <stdio.h>
#include <string.h>

#include "zxhash_dispatch.h"

typedef struct {
    const char* name;
    uint64_t (*hash64)(const void* p, size_t len, uint64_t seed);
    zxh128_t (*hash128)(const void* p, size_t len, uint64_t seed);
    void (*update)(zxh_state_t* st, const void* p, size_t len);
} variant_t;

#if defined(ZXH_DISPATCH_X86)
#define DECLARE(isa)                                                 \
    uint64_t zxh64_##isa(const void* p, size_t len, uint64_t seed);  \
    zxh128_t zxh128_##isa(const void* p, size_t len, uint64_t seed); \
    void zxh_update_##isa(zxh_state_t* st, const void* p, size_t len);
DECLARE(avx2)
DECLARE(avx512)
#endif

static uint8_t data[70000];
static int failures;

static void check(int ok, const char* name, const char* what, size_t len) {
    if (ok) return;
    if (failures++ < 20) printf("FAIL %s, %s, %zu bytes\n", name, what, len);
}

static void compare(const variant_t* v, size_t len, uint64_t seed) {
    const uint8_t* const p = data + len % 64;
    const zxh128_t want = zxh128(p, len, seed), got = v->hash128(p, len, seed);
    check(v->hash64(p, len, seed) == want.lo, v->name, "zxh64", len);
    check(got.lo == want.lo && got.hi == want.hi, v->name, "zxh128", len);
}

int main(void) {
    variant_t v[4];
    const char* const best = zxh_backend_dispatch();
    size_t n = 0, i, len, cut;
    for (i = 0; i < sizeof data; i++) data[i] = (uint8_t)((i * 2654435761U) >> 13);
    printf("compiled for %s, dispatched to %s\n", zxh_backend(), best);

    v[n].name = "dispatch";
    v[n].hash64 = zxh64_dispatch;
    v[n].hash128 = zxh128_dispatch;
    v[n++].update = zxh_update_dispatch;
    v[n].name = "base";
    v[n].hash64 = zxh64;
    v[n].hash128 = zxh128;
    v[n++].update = zxh_update;
#if defined(ZXH_DISPATCH_X86)
    if (!strcmp(best, "avx2") || !strcmp(best, "avx512")) {
        v[n].name = "avx2";
        v[n].hash64 = zxh64_avx2;
        v[n].hash128 = zxh128_avx2;
        v[n++].update = zxh_update_avx2;
    }
    if (!strcmp(best, "avx512")) {
        v[n].name = "avx512";
        v[n].hash64 = zxh64_avx512;
        v[n].hash128 = zxh128_avx512;
        v[n++].update = zxh_update_avx512;
    }
#endif

    for (i = 0; i < n; i++) {
        for (len = 0; len <= 2048; len++) compare(&v[i], len, len % 3 ? len * 77 : 0);
        for (len = 2049; len < sizeof data - 64; len += 1237) compare(&v[i], len, len);
    }
    for (len = 0; len <= 2048; len += 7) { /* one state, passed from one variant to the next */
        for (cut = 1; cut <= 1000; cut = cut * 3 + 1) {
            zxh_state_t st;
            size_t at = 0;
            zxh_init(&st, len);
            for (i = 0; at < len; i++) {
                const size_t k = cut < len - at ? cut : len - at;
                v[i % n].update(&st, data + at, k);
                at += k;
            }
            check(zxh_digest64(&st) == zxh64(data, len, len), "mixed", "streaming", len);
        }
    }
    {
        const uint64_t h = zxh64(data, 5000, 1);
        check(zxh32_dispatch(data, 5000, 1) == (uint32_t)(h ^ (h >> 32)), "dispatch", "zxh32",
              5000);
    }
    printf("%zu implementations compared, %d failures\n", n, failures);
    return failures ? 1 : 0;
}
