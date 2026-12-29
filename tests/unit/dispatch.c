/* SPDX-License-Identifier: BSD-3-Clause */
/*
 * zxhash - Fast non-cryptographic hash
 *
 * Copyright (c) Bertrand Lebonnois.
 */

/* The dispatcher and each variant this CPU can run must give the results of zxhash.h as compiled
 * here, which test.c compares with the reference. */
#include <stdio.h>
#include <string.h>

#include "zxhash_dispatch.h"

#if defined(ZXH_DISPATCH_X86)
#if defined(__GNUC__) || defined(__clang__)
#include <cpuid.h>
#else
#include <intrin.h>
#endif
#elif defined(ZXH_DISPATCH_ARM64) || defined(ZXH_DISPATCH_LOONGARCH)
#include <setjmp.h>
#include <signal.h>
#endif

typedef struct {
    const char* name;
    uint64_t (*hash64)(const void* p, size_t len, uint64_t seed);
    zxh128_t (*hash128)(const void* p, size_t len, uint64_t seed);
    void (*update)(zxh_state_t* st, const void* p, size_t len);
} variant_t;

#if defined(ZXH_DISPATCH_X86) || defined(ZXH_DISPATCH_ARM64) || defined(ZXH_DISPATCH_LOONGARCH)
#define DECLARE(isa)                                                 \
    uint64_t zxh64_##isa(const void* p, size_t len, uint64_t seed);  \
    zxh128_t zxh128_##isa(const void* p, size_t len, uint64_t seed); \
    void zxh_update_##isa(zxh_state_t* st, const void* p, size_t len);
#endif
#if defined(ZXH_DISPATCH_X86)
DECLARE(avx2)
DECLARE(avx512)
#elif defined(ZXH_DISPATCH_ARM64)
DECLARE(sve2)
#elif defined(ZXH_DISPATCH_LOONGARCH)
DECLARE(lsx)
DECLARE(lasx)
#endif

#if defined(ZXH_DISPATCH_X86)
static void cpuid(unsigned leaf, unsigned r[4]) {
#if defined(__GNUC__) || defined(__clang__)
    __cpuid_count(leaf, 0, r[0], r[1], r[2], r[3]);
#else
    __cpuidex((int*)r, (int)leaf, 0);
#endif
}
/* The backend to expect, read from the CPU itself and not as the dispatcher does. */
static const char* expected_backend(void) {
    unsigned r[4], wide, saved;
    cpuid(0, r);
    if (r[0] < 7) return "sse2";
    cpuid(1, r);
    if (!(r[2] >> 27 & 1)) return "sse2"; /* OSXSAVE */
#if defined(__GNUC__) || defined(__clang__)
    {
        unsigned high;
        __asm__ volatile("xgetbv" : "=a"(saved), "=d"(high) : "c"(0));
        (void)high;
    }
#else
    saved = (unsigned)_xgetbv(0);
#endif
    if ((saved & 6) != 6) return "sse2"; /* the system does not save the AVX registers */
#if defined(__APPLE__)
    saved |= 0xE0; /* macOS turns AVX-512 on at the first use */
#endif
    cpuid(7, r);
    wide = 1U << 16; /* AVX512F */
#if defined(_MSC_VER)
    wide |= 1U << 17 | 1U << 28 | 1U << 30 | 1U << 31; /* what /arch:AVX512 may use */
#endif
    if ((r[1] & wide) == wide && (saved & 0xE0) == 0xE0) return "avx512";
    return r[1] >> 5 & 1 ? "avx2" : "sse2";
}
#elif defined(ZXH_DISPATCH_ARM64)
/* The same by running an SVE2 instruction. Only once: the signal stays blocked afterwards. */
static jmp_buf no_sve2;
static void on_sigill(int sig) {
    (void)sig;
    longjmp(no_sve2, 1);
}
static const char* expected_backend(void) {
    if (signal(SIGILL, on_sigill) == SIG_ERR || setjmp(no_sve2)) return "neon";
    __asm__ volatile(".inst 0x44c24820" : : : "v0"); /* umlalb z0.d, z1.s, z2.s */
    signal(SIGILL, SIG_DFL);
    return "sve2";
}
#elif defined(ZXH_DISPATCH_LOONGARCH)
/* The same by running a LASX instruction. Only once: the signal stays blocked afterwards. */
static jmp_buf no_lasx;
static void on_sigill(int sig) {
    (void)sig;
    longjmp(no_lasx, 1);
}
static const char* expected_backend(void) {
    if (signal(SIGILL, on_sigill) == SIG_ERR || setjmp(no_lasx)) return "lsx";
    __asm__ volatile(".word 0x769f0c00" : : : "$f0"); /* xvreplgr2vr.d $xr0, $zero */
    signal(SIGILL, SIG_DFL);
    return "lasx";
}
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
#if defined(ZXH_DISPATCH_X86)
    if (!strcmp(zxh_backend(), "sse2") && strcmp(best, expected_backend())) {
        printf("FAIL this CPU should get %s\n", expected_backend());
        failures++;
    }
#elif defined(ZXH_DISPATCH_ARM64)
    if (!strcmp(zxh_backend(), "neon")) {
        const char* const want = expected_backend();
        if (strcmp(best, want)) {
            printf("FAIL this CPU should get %s\n", want);
            failures++;
        }
    }
#elif defined(ZXH_DISPATCH_LOONGARCH)
    if (!strcmp(zxh_backend(), "lsx")) {
        const char* const want = expected_backend();
        if (strcmp(best, want)) {
            printf("FAIL this CPU should get %s\n", want);
            failures++;
        }
    }
#endif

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
#elif defined(ZXH_DISPATCH_ARM64)
    if (!strcmp(best, "sve2")) {
        v[n].name = "sve2";
        v[n].hash64 = zxh64_sve2;
        v[n].hash128 = zxh128_sve2;
        v[n++].update = zxh_update_sve2;
    }
#elif defined(ZXH_DISPATCH_LOONGARCH)
    if (!strcmp(best, "lsx") || !strcmp(best, "lasx")) {
        v[n].name = "lsx";
        v[n].hash64 = zxh64_lsx;
        v[n].hash128 = zxh128_lsx;
        v[n++].update = zxh_update_lsx;
    }
    if (!strcmp(best, "lasx")) {
        v[n].name = "lasx";
        v[n].hash64 = zxh64_lasx;
        v[n].hash128 = zxh128_lasx;
        v[n++].update = zxh_update_lasx;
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
