/* SPDX-License-Identifier: BSD-3-Clause */
/*
 * zxhash - Fast non-cryptographic checksum
 *
 * Copyright (c) Bertrand Lebonnois.
 */

/*
 * Compile this file once for the dispatcher and, on x86-64, twice more for its variants:
 *   cc -O3 -DZXH_DISPATCH_X86 -c zxhash_dispatch.c -o dispatch.o
 *   cc -O3 -DZXH_VARIANT=avx2 -mavx2 -c zxhash_dispatch.c -o avx2.o
 *   cc -O3 -DZXH_VARIANT=avx512 -mavx512f -c zxhash_dispatch.c -o avx512.o
 * In a shared library, add -fPIC -fvisibility=hidden. Hidden, because two libraries that export
 * these functions, from two versions of zxhash, could call each other's and get other results.
 * Without ZXH_DISPATCH_X86 the dispatcher needs no variant, and calls zxhash.h as compiled.
 *
 * A variant must hold nothing the rest of the program could call by accident: a function shared
 * with other files, compiled here with AVX, would crash the CPUs without it. zxhash.h is safe,
 * its functions are static.
 */
#include "zxhash_dispatch.h"

#define ZXH_DECLARE(isa)                                               \
    uint64_t zxh64_##isa(const void* p, size_t len, uint64_t seed);    \
    zxh128_t zxh128_##isa(const void* p, size_t len, uint64_t seed);   \
    void zxh_update_##isa(zxh_state_t* st, const void* p, size_t len); \
    const char* zxh_backend_##isa(void);
ZXH_DECLARE(avx2)
ZXH_DECLARE(avx512)

#if defined(ZXH_VARIANT)

/* Without its compiler flag a variant would work, but as slowly as the base. Cppcheck ignores
 * these flags, and would report the errors. */
#define ZXH_ID_avx2 2
#define ZXH_ID_avx512 512
#define ZXH_ID_(isa) ZXH_ID_##isa
#define ZXH_ID(isa) ZXH_ID_(isa)
#if ZXH_ID(ZXH_VARIANT) == 2 && !defined(__AVX2__)
/* cppcheck-suppress preprocessorErrorDirective */
#error "ZXH_VARIANT=avx2 needs -mavx2, or /arch:AVX2"
#elif ZXH_ID(ZXH_VARIANT) == 512 && !defined(__AVX512F__)
/* cppcheck-suppress preprocessorErrorDirective */
#error "ZXH_VARIANT=avx512 needs -mavx512f, or /arch:AVX512"
#elif ZXH_ID(ZXH_VARIANT) != 2 && ZXH_ID(ZXH_VARIANT) != 512
#error "ZXH_VARIANT is avx2 or avx512"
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

#elif defined(ZXH_DISPATCH_X86)

#if defined(_MSC_VER)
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
static const zxh_table_t zxh_avx2 = {zxh64_avx2, zxh128_avx2, zxh_update_avx2, zxh_backend_avx2};
static const zxh_table_t zxh_avx512 = {zxh64_avx512, zxh128_avx512, zxh_update_avx512,
                                       zxh_backend_avx512};

/* Both ways also check that the system saves the wide registers. */
static const zxh_table_t* zxh_detect(void) {
#if defined(_MSC_VER)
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

/* Threads may race to set it: they all store the same address, of a constant. */
static const zxh_table_t* zxh_table(void) {
#if defined(_MSC_VER)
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
#define ZXH_NO_SIMD_MAX 640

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
