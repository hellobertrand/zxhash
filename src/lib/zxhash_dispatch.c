/* SPDX-License-Identifier: BSD-3-Clause */
/*
 * zxhash - Fast non-cryptographic hash
 *
 * Copyright (c) Bertrand Lebonnois.
 */

/*
 * Compile this file once for the dispatcher and once more for each of its variants. On x86-64:
 *   cc -O3 -DZXH_DISPATCH_X86 -c zxhash_dispatch.c -o dispatch.o
 *   cc -O3 -DZXH_VARIANT=avx2 -mavx2 -c zxhash_dispatch.c -o avx2.o
 *   cc -O3 -DZXH_VARIANT=avx512 -mavx512f -c zxhash_dispatch.c -o avx512.o
 * On 64-bit ARM with Linux or Android:
 *   cc -O3 -DZXH_DISPATCH_ARM64 -c zxhash_dispatch.c -o dispatch.o
 *   cc -O3 -DZXH_VARIANT=sve2 -march=armv8-a+sve2 -c zxhash_dispatch.c -o sve2.o
 * On 64-bit LoongArch with Linux:
 *   cc -O3 -DZXH_DISPATCH_LOONGARCH -c zxhash_dispatch.c -o dispatch.o
 *   cc -O3 -DZXH_VARIANT=lsx -mlsx -c zxhash_dispatch.c -o lsx.o
 *   cc -O3 -DZXH_VARIANT=lasx -mlasx -c zxhash_dispatch.c -o lasx.o
 * In a shared library, add -fPIC -fvisibility=hidden. Hidden, because two libraries that export
 * these functions, from two versions of zxhash, could call each other's and get other results.
 * Without ZXH_DISPATCH_* the dispatcher needs no variant, and calls zxhash.h as compiled.
 *
 * A variant must hold nothing the rest of the program could call by accident: a function shared
 * with other files, compiled here with AVX, SVE2 or LASX, would crash the CPUs without it.
 * zxhash.h is safe, its functions are static.
 */
#include "zxhash_dispatch.h"

#define ZXH_DECLARE(isa)                                               \
    uint64_t zxh64_##isa(const void* p, size_t len, uint64_t seed);    \
    zxh128_t zxh128_##isa(const void* p, size_t len, uint64_t seed);   \
    void zxh_update_##isa(zxh_state_t* st, const void* p, size_t len); \
    const char* zxh_backend_##isa(void);
ZXH_DECLARE(avx2)
ZXH_DECLARE(avx512)
ZXH_DECLARE(sve2)
ZXH_DECLARE(lsx)
ZXH_DECLARE(lasx)

#if defined(ZXH_VARIANT)

/* Without its compiler flag a variant would work, but as slowly as the base. Cppcheck ignores
 * these flags, and would report the errors. */
#define ZXH_ID_avx2 2
#define ZXH_ID_avx512 512
#define ZXH_ID_sve2 9
#define ZXH_ID_lsx 128
#define ZXH_ID_lasx 256
#define ZXH_ID_(isa) ZXH_ID_##isa
#define ZXH_ID(isa) ZXH_ID_(isa)
#if ZXH_ID(ZXH_VARIANT) == 2 && !defined(__AVX2__)
/* cppcheck-suppress preprocessorErrorDirective */
#error "ZXH_VARIANT=avx2 needs -mavx2, or /arch:AVX2"
#elif ZXH_ID(ZXH_VARIANT) == 512 && !defined(__AVX512F__)
/* cppcheck-suppress preprocessorErrorDirective */
#error "ZXH_VARIANT=avx512 needs -mavx512f, or /arch:AVX512"
#elif ZXH_ID(ZXH_VARIANT) == 9 && !defined(__ARM_FEATURE_SVE2)
/* cppcheck-suppress preprocessorErrorDirective */
#error "ZXH_VARIANT=sve2 needs -march=armv8-a+sve2"
#elif ZXH_ID(ZXH_VARIANT) == 128 && !defined(__loongarch_sx)
/* cppcheck-suppress preprocessorErrorDirective */
#error "ZXH_VARIANT=lsx needs -mlsx"
#elif ZXH_ID(ZXH_VARIANT) == 256 && !defined(__loongarch_asx)
/* cppcheck-suppress preprocessorErrorDirective */
#error "ZXH_VARIANT=lasx needs -mlasx"
#elif ZXH_ID(ZXH_VARIANT) != 2 && ZXH_ID(ZXH_VARIANT) != 512 && ZXH_ID(ZXH_VARIANT) != 9 && \
    ZXH_ID(ZXH_VARIANT) != 128 && ZXH_ID(ZXH_VARIANT) != 256
#error "ZXH_VARIANT is avx2, avx512, sve2, lsx or lasx"
#endif

#define ZXH_DEFINE_(isa)                                                                           \
    uint64_t zxh64_##isa(const void* p, size_t len, uint64_t seed) { return zxh64(p, len, seed); } \
    zxh128_t zxh128_##isa(const void* p, size_t len, uint64_t seed) {                              \
        return zxh128(p, len, seed);                                                               \
    }                                                                                              \
    void zxh_update_##isa(zxh_state_t* st, const void* p, size_t len) { zxh_update(st, p, len); }  \
    const char* zxh_backend_##isa(void) { return zxh_backend(); }
#define ZXH_DEFINE(isa) ZXH_DEFINE_(isa)
ZXH_DEFINE(ZXH_VARIANT)

#elif defined(ZXH_DISPATCH_X86) || defined(ZXH_DISPATCH_ARM64) || defined(ZXH_DISPATCH_LOONGARCH)

#if defined(ZXH_DISPATCH_ARM64)
#include <sys/auxv.h>
#if !defined(HWCAP2_SVE2) /* musl */
#define HWCAP2_SVE2 (1U << 1)
#endif
#elif defined(ZXH_DISPATCH_LOONGARCH)
#include <sys/auxv.h>
#if !defined(HWCAP_LOONGARCH_LASX) /* musl */
#define HWCAP_LOONGARCH_LSX (1U << 4)
#define HWCAP_LOONGARCH_LASX (1U << 5)
#endif
#elif defined(_MSC_VER)
#define WIN32_LEAN_AND_MEAN
#include <intrin.h>
#include <windows.h>
#endif

typedef struct {
    uint64_t (*hash64)(const void* p, size_t len, uint64_t seed);
    zxh128_t (*hash128)(const void* p, size_t len, uint64_t seed);
    void (*update)(zxh_state_t* st, const void* p, size_t len);
    const char* (*backend)(void);
} zxh_table_t;

static const zxh_table_t zxh_base = {zxh64, zxh128, zxh_update, zxh_backend};
#if defined(ZXH_DISPATCH_ARM64)
static const zxh_table_t zxh_sve2 = {zxh64_sve2, zxh128_sve2, zxh_update_sve2, zxh_backend_sve2};
#elif defined(ZXH_DISPATCH_LOONGARCH)
static const zxh_table_t zxh_lsx = {zxh64_lsx, zxh128_lsx, zxh_update_lsx, zxh_backend_lsx};
static const zxh_table_t zxh_lasx = {zxh64_lasx, zxh128_lasx, zxh_update_lasx, zxh_backend_lasx};
#else
static const zxh_table_t zxh_avx2 = {zxh64_avx2, zxh128_avx2, zxh_update_avx2, zxh_backend_avx2};
static const zxh_table_t zxh_avx512 = {zxh64_avx512, zxh128_avx512, zxh_update_avx512,
                                       zxh_backend_avx512};
#endif

/* Every way also checks that the system saves the wide registers. */
static const zxh_table_t* zxh_detect(void) {
#if defined(ZXH_DISPATCH_ARM64)
    if (getauxval(AT_HWCAP2) & HWCAP2_SVE2) return &zxh_sve2;
#elif defined(ZXH_DISPATCH_LOONGARCH)
    const unsigned long caps = getauxval(AT_HWCAP);
    if (caps & HWCAP_LOONGARCH_LASX) return &zxh_lasx;
    if (caps & HWCAP_LOONGARCH_LSX) return &zxh_lsx;
#elif defined(_MSC_VER)
    if (IsProcessorFeaturePresent(41)) { /* PF_AVX512F_INSTRUCTIONS_AVAILABLE */
        /* /arch:AVX512 also lets the compiler use DQ, CD, BW and VL */
        const unsigned need = 1U << 17 | 1U << 28 | 1U << 30 | 1U << 31;
        int r[4];
        __cpuidex(r, 7, 0);
        if (((unsigned)r[1] & need) == need) return &zxh_avx512;
    }
    if (IsProcessorFeaturePresent(40)) return &zxh_avx2; /* PF_AVX2_INSTRUCTIONS_AVAILABLE */
#else
    __builtin_cpu_init();
    if (__builtin_cpu_supports("avx512f")) return &zxh_avx512;
    if (__builtin_cpu_supports("avx2")) return &zxh_avx2;
#endif
    return &zxh_base;
}

/* Threads may race to set it: they all store the same address, of a constant. Not atomic on
 * LoongArch, where gcc adds a memory barrier to the read. */
static const zxh_table_t* zxh_table(void) {
#if defined(_MSC_VER) || defined(ZXH_DISPATCH_LOONGARCH)
    static const zxh_table_t* volatile table;
    const zxh_table_t* t = table;
    if (!t) table = t = zxh_detect();
#else
    static const zxh_table_t* table;
    const zxh_table_t* t = __atomic_load_n(&table, __ATOMIC_RELAXED);
    if (!t) {
        t = zxh_detect();
        __atomic_store_n(&table, t, __ATOMIC_RELAXED);
    }
#endif
    return t;
}

/* Up to this length the hash uses no SIMD: no need to look for a backend. */
#if defined(ZXH_DISPATCH_LOONGARCH)
#define ZXH_NO_SIMD_MAX 192
#else
#define ZXH_NO_SIMD_MAX 640
#endif

uint64_t zxh64_dispatch(const void* p, size_t len, uint64_t seed) {
    if (len <= ZXH_NO_SIMD_MAX) return zxh64(p, len, seed);
    return zxh_table()->hash64(p, len, seed);
}
zxh128_t zxh128_dispatch(const void* p, size_t len, uint64_t seed) {
    if (len <= ZXH_NO_SIMD_MAX) return zxh128(p, len, seed);
    return zxh_table()->hash128(p, len, seed);
}
void zxh_update_dispatch(zxh_state_t* st, const void* ptr, size_t len) {
    zxh_table()->update(st, ptr, len);
}
const char* zxh_backend_dispatch(void) { return zxh_table()->backend(); }

#else

uint64_t zxh64_dispatch(const void* p, size_t len, uint64_t seed) { return zxh64(p, len, seed); }
zxh128_t zxh128_dispatch(const void* p, size_t len, uint64_t seed) { return zxh128(p, len, seed); }
void zxh_update_dispatch(zxh_state_t* st, const void* ptr, size_t len) { zxh_update(st, ptr, len); }
const char* zxh_backend_dispatch(void) { return zxh_backend(); }

#endif

#if !defined(ZXH_VARIANT)
uint32_t zxh32_dispatch(const void* p, size_t len, uint64_t seed) {
    const uint64_t h = zxh64_dispatch(p, len, seed);
    return (uint32_t)(h ^ (h >> 32));
}
#endif
