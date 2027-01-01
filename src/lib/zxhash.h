/* SPDX-License-Identifier: BSD-3-Clause */
/*
 * zxhash - Fast non-cryptographic hash
 *
 * Copyright (c) Bertrand Lebonnois.
 */

/**
 * @file zxhash.h
 * @brief Fast 128/64/32-bit non-cryptographic hash. Single header, C99.
 */

/*
 * Tuned for data chunks of 4 KiB and more. Same result on every backend, picked at compile
 * time: AVX-512F, AVX2, SSE2, SVE2, NEON, RVV, LASX, LSX, wasm SIMD128, scalar (ZXH_SCALAR
 * forces scalar, ZXH_NO_INT128 avoids unsigned __int128).
 *
 * NOT a cryptographic hash: it detects accidental corruption, not attacks.
 *
 * Definition: docs/SPECIFICATION.md in https://github.com/hellobertrand/zxhash.
 * Results may change before version 1.0.
 * Inspired by lanehash and rapidhash.
 */
#ifndef ZXHASH_H
#define ZXHASH_H

#include <stddef.h>
#include <stdint.h>

/**
 * @defgroup version Library Version
 * @{
 */
/** @brief Major version number. */
#define ZXH_VERSION_MAJOR 0
/** @brief Minor version number. */
#define ZXH_VERSION_MINOR 1
/** @brief Patch version number. */
#define ZXH_VERSION_PATCH 0
/** @brief Version as one integer, MAJOR * 10000 + MINOR * 100 + PATCH. */
#define ZXH_VERSION_NUMBER (ZXH_VERSION_MAJOR * 10000 + ZXH_VERSION_MINOR * 100 + ZXH_VERSION_PATCH)
/** @} */

#if defined(__BYTE_ORDER__) && defined(__ORDER_BIG_ENDIAN__) && \
    (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
#define ZXH_BIG_ENDIAN 1
#endif

#if !defined(ZXH_SCALAR) && !defined(ZXH_BIG_ENDIAN)
#if defined(__AVX512F__)
#define ZXH_AVX512 1
#include <immintrin.h>
#elif defined(__AVX2__)
#define ZXH_AVX2 1
#include <immintrin.h>
#elif defined(__SSE2__) || (defined(_M_X64) && !defined(_M_ARM64EC))
#define ZXH_SSE2 1
#include <emmintrin.h>
#elif defined(__ARM_NEON) || defined(__ARM_NEON__) || defined(_M_ARM64)
#define ZXH_NEON 1
#include <arm_neon.h>
#if defined(__ARM_FEATURE_SVE2) && defined(__aarch64__) && defined(__GNUC__)
#define ZXH_SVE2 1 /* NEON, but for the products of the main loop */
#if !defined(__clang__) && __GNUC__ < 14
#include <arm_sve.h>
#endif
#endif
#elif defined(__wasm_simd128__)
#define ZXH_WASM 1
#include <wasm_simd128.h>
#elif defined(__loongarch_asx)
#define ZXH_LASX 1
#include <lasxintrin.h>
#elif defined(__loongarch_sx)
#define ZXH_LSX 1
#include <lsxintrin.h>
#elif defined(__riscv_v_intrinsic) && defined(__riscv_v_elen) && defined(__riscv_v_min_vlen)
/* RVV 1.0 with 64-bit lanes, and the __riscv_ names of the intrinsics. */
#if __riscv_v_intrinsic >= 11000 && __riscv_v_elen >= 64 && __riscv_v_min_vlen >= 128
#define ZXH_RVV 1
#include <riscv_vector.h>
#endif
#endif
#endif
#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#endif

/* The builtin stays a plain load under -ffreestanding, as in kernels. */
#if !defined(ZXH_MEMCPY)
#if defined(__GNUC__) || defined(__clang__)
#define ZXH_MEMCPY(dst, src, n) __builtin_memcpy((dst), (src), (n))
#else
#include <string.h>
#define ZXH_MEMCPY(dst, src, n) memcpy((dst), (src), (n))
#endif
#endif

#if defined(__GNUC__) || defined(__clang__)
#define ZXH_INLINE static inline __attribute__((always_inline))
#define ZXH_NOINLINE static __attribute__((noinline, unused))
#elif defined(_MSC_VER)
#define ZXH_INLINE static __forceinline
#define ZXH_NOINLINE static __declspec(noinline)
#else
#define ZXH_INLINE static inline
#define ZXH_NOINLINE static
#endif

/* Part of the definition: other values give other results. */
#define ZXH_STRIDE 384
#define ZXH_LANES (ZXH_STRIDE / 8)       /* 64-bit words of state */
#define ZXH_SHORT_MAX 192                /* longest input of zxh_short */
#define ZXH_MID_MAX 640                  /* longest input of zxh_mid, at most 2 * ZXH_STRIDE */
#define ZXH_JOINED 16                    /* 64-bit words left once the rows are joined */
#define ZXH_GOLDEN 0x9E3779B97F4A7C15ULL /* 2^64 / golden ratio, for the length */

/* The first 52 outputs of splitmix64 from state 0. */
static const uint64_t zxh_k[52] = {
    0xE220A8397B1DCDAFULL, 0x6E789E6AA1B965F4ULL, 0x06C45D188009454FULL, 0xF88BB8A8724C81ECULL,
    0x1B39896A51A8749BULL, 0x53CB9F0C747EA2EAULL, 0x2C829ABE1F4532E1ULL, 0xC584133AC916AB3CULL,
    0x3EE5789041C98AC3ULL, 0xF3B8488C368CB0A6ULL, 0x657EECDD3CB13D09ULL, 0xC2D326E0055BDEF6ULL,
    0x8621A03FE0BBDB7BULL, 0x8E1F7555983AA92FULL, 0xB54E0F1600CC4D19ULL, 0x84BB3F97971D80ABULL,
    0x7D29825C75521255ULL, 0xC3CF17102B7F7F86ULL, 0x3466E9A083914F64ULL, 0xD81A8D2B5A4485ACULL,
    0xDB01602B100B9ED7ULL, 0xA9038A921825F10DULL, 0xEDF5F1D90DCA2F6AULL, 0x54496AD67BD2634CULL,
    0xDD7C01D4F5407269ULL, 0x935E82F1DB4C4F7BULL, 0x69B82EBC92233300ULL, 0x40D29EB57DE1D510ULL,
    0xA2F09DABB45C6316ULL, 0xEE521D7A0F4D3872ULL, 0xF16952EE72F3454FULL, 0x377D35DEA8E40225ULL,
    0x0C7DE8064963BAB0ULL, 0x05582D37111AC529ULL, 0xD254741F599DC6F7ULL, 0x69630F7593D108C3ULL,
    0x417EF96181DAA383ULL, 0x3C3C41A3B43343A1ULL, 0x6E19905DCBE531DFULL, 0x4FA9FA7324851729ULL,
    0x84EB4454A792922AULL, 0x134F7096918175CEULL, 0x07DC930B302278A8ULL, 0x12C015A97019E937ULL,
    0xCC06C31652EBF438ULL, 0xECEE65630A691E37ULL, 0x3E84ECB1763E79ADULL, 0x690ED476743AAE49ULL,
    0x774615D7B1A1F2E1ULL, 0x22B353F04F4F52DAULL, 0xE3DDD86BA71A5EB1ULL, 0xDF268ADEB6513356ULL};

/* Hides where x comes from, so that the compiler neither vectorizes the scalar mixing nor rebuilds
 * the keys 16 bits at a time: both are slower. */
#if (defined(__x86_64__) || defined(__aarch64__) || defined(__loongarch64) || \
     (defined(__riscv) && __riscv_xlen == 64)) &&                             \
    defined(__GNUC__)
#define ZXH_HIDE(x) __asm__("" : "+r"(x))
#else
#define ZXH_HIDE(x) ((void)0)
#endif

ZXH_INLINE const uint64_t* zxh_keys(void) {
    const uint64_t* k = zxh_k;
    ZXH_HIDE(k);
    return k;
}

/* By default, RISC-V compilers read every word byte by byte, even the aligned ones. */
#if defined(__riscv) && defined(__GNUC__) && !defined(__riscv_misaligned_fast) && \
    !defined(ZXH_BIG_ENDIAN)
#define ZXH_STRICT_ALIGN 1
#endif

ZXH_INLINE uint64_t zxh_le32(const uint8_t* p) {
#if defined(ZXH_BIG_ENDIAN) || defined(ZXH_STRICT_ALIGN)
    return (uint64_t)p[0] | ((uint64_t)p[1] << 8) | ((uint64_t)p[2] << 16) | ((uint64_t)p[3] << 24);
#else
    uint32_t v;
    ZXH_MEMCPY(&v, p, sizeof v);
    return v;
#endif
}

/* zxh_word() reads where zxh_pair() or zxh_align() says, zxh_le64() anywhere. */
#if defined(ZXH_STRICT_ALIGN)
ZXH_INLINE uint64_t zxh_word(const uint8_t* p) {
    uint64_t v;
    ZXH_MEMCPY(&v, __builtin_assume_aligned(p, 8), sizeof v);
    return v;
}

ZXH_INLINE uint64_t zxh_bytes(const uint8_t* p) {
    uint64_t v;
#if defined(ZXH_RVV) /* a vector load */
    ZXH_MEMCPY(&v, p, sizeof v);
#else
    v = zxh_le32(p) | (zxh_le32(p + 4) << 32);
#endif
    ZXH_HIDE(v); /* else clang reads aligned words this way too */
    return v;
}

ZXH_INLINE uint64_t zxh_le64(const uint8_t* p) {
    if ((uintptr_t)p % 8) return zxh_bytes(p);
    return zxh_word(p);
}

/* w, with the 16 bytes at p */
ZXH_INLINE const uint8_t* zxh_pair(const uint8_t* p, uint64_t w[2]) {
    if ((uintptr_t)p % 8 == 0) {
        w[0] = zxh_word(p);
        w[1] = zxh_word(p + 8);
    } else {
#if defined(ZXH_RVV)
        uint64_t v[2];
        ZXH_MEMCPY(v, p, sizeof v);
        w[0] = v[0];
        w[1] = v[1];
        ZXH_HIDE(w[0]);
        ZXH_HIDE(w[1]);
#else
        w[0] = zxh_bytes(p);
        w[1] = zxh_bytes(p + 8);
#endif
    }
    return (const uint8_t*)w;
}

/* p, or its n bytes copied to t if it is not aligned */
ZXH_INLINE const uint8_t* zxh_align(const uint8_t* p, size_t n, uint64_t* t) {
    if ((uintptr_t)p % 8) {
        ZXH_MEMCPY(t, p, n);
        return (const uint8_t*)t;
    }
    return p;
}
#else
ZXH_INLINE uint64_t zxh_word(const uint8_t* p) {
    uint64_t v;
#if defined(ZXH_BIG_ENDIAN)
    v = zxh_le32(p) | (zxh_le32(p + 4) << 32);
#else
    ZXH_MEMCPY(&v, p, sizeof v);
#endif
    return v;
}

ZXH_INLINE uint64_t zxh_le64(const uint8_t* p) { return zxh_word(p); }

ZXH_INLINE const uint8_t* zxh_pair(const uint8_t* p, uint64_t w[2]) {
    (void)w;
    return p;
}

ZXH_INLINE const uint8_t* zxh_align(const uint8_t* p, size_t n, uint64_t* t) {
    (void)n;
    (void)t;
    return p;
}
#endif

/* the two halves of the 128-bit product a * b */
ZXH_INLINE void zxh_mul(uint64_t a, uint64_t b, uint64_t* lo, uint64_t* hi) {
#if defined(__SIZEOF_INT128__) && !defined(ZXH_NO_INT128)
    __extension__ typedef unsigned __int128 zxh_u128;
    const zxh_u128 r = (zxh_u128)a * b;
    *lo = (uint64_t)r;
    *hi = (uint64_t)(r >> 64);
#elif defined(_MSC_VER) && !defined(__clang__) && (defined(_M_X64) || defined(_M_ARM64)) && \
    !defined(ZXH_NO_INT128)
    *lo = a * b;
    *hi = __umulh(a, b);
#else
    const uint64_t x = a >> 32;
    const uint64_t y = b >> 32;
    const uint64_t t = x * (uint32_t)b + (((uint64_t)(uint32_t)a * (uint32_t)b) >> 32);
    const uint64_t u = y * (uint32_t)a + (uint32_t)t;
    *lo = a * b;
    *hi = x * y + (t >> 32) + (u >> 32);
#endif
}

ZXH_INLINE uint64_t zxh_fold(uint64_t a, uint64_t b) {
    uint64_t lo, hi;
    zxh_mul(a, b, &lo, &hi);
    return lo ^ hi;
}

/* a * m modulo 2^64 - 1, except that a = 2^64 - 1 stays as it is. Mixes like zxh_fold(), but two
 * values of a never give the same result if m and 2^64 - 1 have no common factor. */
ZXH_INLINE uint64_t zxh_turn(uint64_t a, uint64_t m) {
    uint64_t lo, hi;
    zxh_mul(a, m, &lo, &hi);
    lo += hi;
    return lo + (lo < hi); /* the carry */
}

/* Mixes two words into the pair s. Adding them to their own product keeps a zero factor from
 * erasing the other one. */
ZXH_INLINE void zxh_absorb(uint64_t s[2], uint64_t a, uint64_t b) {
    uint64_t lo, hi;
    zxh_mul(a, b, &lo, &hi);
    s[0] ^= lo ^ a; /* not +: slower madd on AArch64 */
    s[1] += hi ^ b;
    ZXH_HIDE(s[0]);
    ZXH_HIDE(s[1]);
}

/* The 16 bytes at p under key pair i. */
ZXH_INLINE void zxh_piece(uint64_t s[3], const uint8_t* p, const uint64_t* k, size_t i,
                          uint64_t seed) {
    uint64_t ka = k[2 * i] + seed, kb = k[2 * i + 1] + seed, w[2];
    ZXH_HIDE(ka);
    ZXH_HIDE(kb);
    p = zxh_pair(p, w);
    s[2] += zxh_word(p) + zxh_word(p + 8);
    zxh_absorb(s, zxh_word(p) ^ ka, zxh_word(p + 8) ^ kb);
}

/** @brief 128-bit result. */
typedef struct {
    uint64_t lo; /**< Low half, equal to zxh64() of the same input. */
    uint64_t hi; /**< High half. */
} zxh128_t;

/* Known limit of zxh64 and zxh32, from 9 to ZXH_MID_MAX bytes: a factor of 0 or 1 can hide a change
 * of the other one. About 1 chance in 2^64 by accident, but easy on purpose. */

/* From the pair s to the result; k is zxh_k. */
ZXH_INLINE uint64_t zxh_end64(const uint64_t s[2], const uint64_t* k, uint64_t len, uint64_t seed) {
    return zxh_fold((s[0] + len * ZXH_GOLDEN) ^ k[50], s[1] ^ (k[51] + seed));
}
/* s[2], the sum of the words, keeps a change that a factor of 0 or 1 hides from s[0] and s[1]. */
ZXH_INLINE zxh128_t zxh_end128(const uint64_t s[3], const uint64_t* k, uint64_t len,
                               uint64_t seed) {
    zxh128_t h;
    h.lo = zxh_end64(s, k, len, seed);
    h.hi = zxh_fold((s[0] + (len + s[2]) * ZXH_GOLDEN) ^ k[48], s[1] ^ (k[49] + seed));
    return h;
}

/* len <= 8. The input fits in the word x and each step can be undone: for a given length and seed,
 * two inputs never give the same half of the result. */
ZXH_INLINE zxh128_t zxh_tiny(const uint64_t* k, const uint8_t* p, size_t len, uint64_t seed) {
    /* seed times a constant: else small seeds with small keys give results close to one another */
    const uint64_t t = k[1] + len * ZXH_GOLDEN + seed * k[6];
    uint64_t u = t ^ k[2], x = 0;
    zxh128_t h;
    ZXH_HIDE(u); /* ready before x: else the high half waits for one more operation */
    if (len >= 4) {
#if defined(ZXH_STRICT_ALIGN)
        if (len == 8)
            x = zxh_le64(p);
        else
#endif
            x = zxh_le32(p) | (zxh_le32(p + len - 4) << 32);
    } else if (len > 0) {
        x = (uint64_t)p[0] | ((uint64_t)p[len >> 1] << 8) | ((uint64_t)p[len - 1] << 16);
    }
    x ^= seed;
    /* No shift by 32: the halves of x are equal when len is 4, and equal changes in both halves of
     * the result would cancel out in zxh32(). */
    x ^= x >> 33;
    x *= k[13];
    h.lo = zxh_turn(x ^ t ^ (x >> 26), k[14]);
    h.hi = zxh_turn(x ^ u ^ (x >> 26), k[15]);
    return h;
}

/* len <= 16 */
ZXH_INLINE zxh128_t zxh_small(const uint64_t* k, const uint8_t* p, size_t len, uint64_t seed) {
    uint64_t s[3] = {0, 0, 0}, a, b;
    if (len <= 8) return zxh_tiny(k, p, len, seed);
    a = zxh_le64(p);
    b = zxh_le64(p + len - 8);
    s[2] = a + b;
    zxh_absorb(s, a ^ (k[0] + seed), b ^ (k[1] + seed));
    return zxh_end128(s, k, len, seed);
}

/* 16 < len <= ZXH_SHORT_MAX */
ZXH_INLINE void zxh_short(uint64_t s[3], const uint64_t* k, const uint8_t* p, size_t len,
                          uint64_t seed) {
    const uint8_t* const e = p + len;
    const uint64_t* const k0 = k;
    if (len <= 128) { /* from both ends */
        if (len > 32) {
            if (len > 64) {
                if (len > 96) {
                    zxh_piece(s, p + 48, k, 6, seed);
                    zxh_piece(s, e - 64, k, 7, seed);
                }
                zxh_piece(s, p + 32, k, 4, seed);
                zxh_piece(s, e - 48, k, 5, seed);
            }
            zxh_piece(s, p + 16, k, 2, seed);
            zxh_piece(s, e - 32, k, 3, seed);
        }
        zxh_piece(s, p, k, 0, seed);
    } else {
        do {
            zxh_piece(s, p, k, 0, seed);
            zxh_piece(s, p + 16, k, 1, seed);
            zxh_piece(s, p + 32, k, 2, seed);
            zxh_piece(s, p + 48, k, 3, seed);
            p += 64;
            k += 8;
            ZXH_HIDE(p);
            ZXH_HIDE(k);
        } while (p < e - 64);
        for (; p < e - 16; p += 16, k += 2) zxh_piece(s, p, k, 0, seed);
    }
    zxh_piece(s, e - 16, k0, 23, seed);
}

ZXH_INLINE void zxh_chain(uint64_t c[2], const uint8_t* p, int first) {
    const uint64_t a = zxh_word(p) ^ c[0];
    const uint64_t b = zxh_word(p + 8) ^ c[1];
    zxh_mul(a, b, &c[0], &c[1]);
    if (first) {
        c[0] ^= a;
        c[1] += b;
    }
    ZXH_HIDE(c[0]);
    ZXH_HIDE(c[1]);
}
ZXH_INLINE void zxh_chain_start(uint64_t c[2], const uint8_t* p, const uint64_t* k, uint64_t seed) {
    c[0] = k[0] + seed;
    c[1] = k[1] + seed;
    zxh_chain(c, p, 1);
}
/* Four chains hide the latency of the multiplier. */
ZXH_INLINE void zxh_chains(uint64_t c[4][2], const uint8_t* p) {
    zxh_chain(c[0], p, 0);
    zxh_chain(c[1], p + 16, 0);
    zxh_chain(c[2], p + 32, 0);
    zxh_chain(c[3], p + 48, 0);
}

/* ZXH_SHORT_MAX < len <= ZXH_MID_MAX */
ZXH_INLINE void zxh_mid(uint64_t s[2], const uint64_t* k, const uint8_t* p, size_t len,
                        uint64_t seed) {
    const uint8_t* const last = p + len - 64;
    uint64_t c[4][2], t[8];
    zxh_chain_start(c[0], p, k, seed);
    zxh_chain_start(c[1], p + 16, k + 2, seed);
    zxh_chain_start(c[2], p + 32, k + 4, seed);
    zxh_chain_start(c[3], p + 48, k + 6, seed);
    p += 64;
    do {
        zxh_chains(c, p);
        p += 64;
        ZXH_HIDE(p);
    } while (p < last);
    zxh_chains(c, zxh_align(last, sizeof t, t));
    zxh_absorb(s, c[0][0] ^ k[8], c[0][1] ^ k[9]);
    zxh_absorb(s, c[1][0] ^ k[10], c[1][1] ^ k[11]);
    zxh_absorb(s, c[2][0] ^ k[12], c[2][1] ^ k[13]);
    zxh_absorb(s, c[3][0] ^ k[14], c[3][1] ^ k[15]);
}

/* Vector layer: zxh_v holds ZXH_W bytes. ZXH_LO / ZXH_HI(a, x, y) add to a the products of the
 * 32-bit words in the low / high 64 bits of each 128-bit piece of x and y. */
#if defined(ZXH_AVX512)
typedef __m512i zxh_v;
#define ZXH_W 64
#define ZXH_LOAD(p) _mm512_loadu_si512((const void*)(p))
#define ZXH_STORE(p, v) _mm512_storeu_si512((void*)(p), (v))
#define ZXH_SET1(x) _mm512_set1_epi64((long long)(x))
#define ZXH_ADD(a, b) _mm512_add_epi64((a), (b))
#define ZXH_XOR(a, b) _mm512_xor_si512((a), (b))
#define ZXH_LO(a, x, y) \
    ZXH_ADD(a, _mm512_mul_epu32(_mm512_unpacklo_epi32(x, x), _mm512_unpacklo_epi32(y, y)))
#define ZXH_HI(a, x, y) \
    ZXH_ADD(a, _mm512_mul_epu32(_mm512_unpackhi_epi32(x, x), _mm512_unpackhi_epi32(y, y)))
#define ZXH_EVENS(a, x, y) ZXH_ADD(a, _mm512_mul_epu32(x, y))
#define ZXH_ODDS(a, x, y) \
    ZXH_ADD(a, _mm512_mul_epu32(_mm512_srli_epi64(x, 32), _mm512_srli_epi64(y, 32)))
#elif defined(ZXH_AVX2)
typedef __m256i zxh_v;
#define ZXH_W 32
#define ZXH_LOAD(p) _mm256_loadu_si256((const __m256i*)(const void*)(p))
#define ZXH_STORE(p, v) _mm256_storeu_si256((__m256i*)(void*)(p), (v))
#define ZXH_SET1(x) _mm256_set1_epi64x((long long)(x))
#define ZXH_ADD(a, b) _mm256_add_epi64((a), (b))
#define ZXH_XOR(a, b) _mm256_xor_si256((a), (b))
#define ZXH_LO(a, x, y) \
    ZXH_ADD(a, _mm256_mul_epu32(_mm256_unpacklo_epi32(x, x), _mm256_unpacklo_epi32(y, y)))
#define ZXH_HI(a, x, y) \
    ZXH_ADD(a, _mm256_mul_epu32(_mm256_unpackhi_epi32(x, x), _mm256_unpackhi_epi32(y, y)))
#define ZXH_EVENS(a, x, y) ZXH_ADD(a, _mm256_mul_epu32(x, y))
#define ZXH_ODDS(a, x, y) \
    ZXH_ADD(a, _mm256_mul_epu32(_mm256_srli_epi64(x, 32), _mm256_srli_epi64(y, 32)))
#elif defined(ZXH_SSE2)
typedef __m128i zxh_v;
#define ZXH_W 16
#define ZXH_LOAD(p) _mm_loadu_si128((const __m128i*)(const void*)(p))
#define ZXH_STORE(p, v) _mm_storeu_si128((__m128i*)(void*)(p), (v))
#define ZXH_SET1(x) _mm_set1_epi64x((long long)(x))
#define ZXH_ADD(a, b) _mm_add_epi64((a), (b))
#define ZXH_XOR(a, b) _mm_xor_si128((a), (b))
#define ZXH_LO(a, x, y) \
    ZXH_ADD(a, _mm_mul_epu32(_mm_unpacklo_epi32(x, x), _mm_unpacklo_epi32(y, y)))
#define ZXH_HI(a, x, y) \
    ZXH_ADD(a, _mm_mul_epu32(_mm_unpackhi_epi32(x, x), _mm_unpackhi_epi32(y, y)))
#define ZXH_EVENS(a, x, y) ZXH_ADD(a, _mm_mul_epu32(x, y))
#define ZXH_ODDS(a, x, y) ZXH_ADD(a, _mm_mul_epu32(_mm_srli_epi64(x, 32), _mm_srli_epi64(y, 32)))
#elif defined(ZXH_NEON)
typedef uint64x2_t zxh_v;
#define ZXH_W 16
#define ZXH_LOAD(p) vreinterpretq_u64_u8(vld1q_u8((const uint8_t*)(p)))
#define ZXH_STORE(p, v) vst1q_u8((uint8_t*)(p), vreinterpretq_u8_u64(v))
#define ZXH_SET1(x) vdupq_n_u64(x)
#define ZXH_ADD(a, b) vaddq_u64((a), (b))
#define ZXH_XOR(a, b) veorq_u64((a), (b))
#define ZXH_32(x) vreinterpretq_u32_u64(x)
#define ZXH_LO(a, x, y) vmlal_u32((a), vget_low_u32(ZXH_32(x)), vget_low_u32(ZXH_32(y)))
#if defined(__aarch64__) || defined(_M_ARM64)
#define ZXH_HI(a, x, y) vmlal_high_u32((a), ZXH_32(x), ZXH_32(y))
#else
#define ZXH_HI(a, x, y) vmlal_u32((a), vget_high_u32(ZXH_32(x)), vget_high_u32(ZXH_32(y)))
#endif
#if defined(ZXH_SVE2)
/* These multiply halves of lanes, which NEON cannot. Assembly on the low 128 bits of the registers:
 * gcc goes through memory to convert between NEON and SVE types. */
#if defined(__clang__)
#define ZXH_MLAL(op, a, x, y) __asm__(op " %z0.d, %z1.s, %z2.s" : "+w"(a) : "w"(x), "w"(y))
#elif __GNUC__ >= 14
#define ZXH_MLAL(op, a, x, y) __asm__(op " %Z0.d, %Z1.s, %Z2.s" : "+w"(a) : "w"(x), "w"(y))
#else
/* Older gcc cannot name the z register of a NEON type: empty assembly changes the type in place. */
#define ZXH_RETYPE(to, from) __asm__("" : "=w"(to) : "0"(from))
#define ZXH_MLAL(op, a, x, y)                                          \
    {                                                                  \
        svuint64_t a_, x_, y_;                                         \
        ZXH_RETYPE(a_, a);                                             \
        ZXH_RETYPE(x_, x);                                             \
        ZXH_RETYPE(y_, y);                                             \
        __asm__(op " %0.d, %1.s, %2.s" : "+w"(a_) : "w"(x_), "w"(y_)); \
        ZXH_RETYPE(a, a_);                                             \
    }
#endif
ZXH_INLINE zxh_v zxh_evens(zxh_v a, zxh_v x, zxh_v y) {
    ZXH_MLAL("umlalb", a, x, y);
    return a;
}
ZXH_INLINE zxh_v zxh_odds(zxh_v a, zxh_v x, zxh_v y) {
    ZXH_MLAL("umlalt", a, x, y);
    return a;
}
#define ZXH_EVENS(a, x, y) zxh_evens((a), (x), (y))
#define ZXH_ODDS(a, x, y) zxh_odds((a), (x), (y))
#elif defined(__aarch64__) || defined(_M_ARM64)
#define ZXH_SPLIT(lo, hi, x, y)                                               \
    const zxh_v lo = vreinterpretq_u64_u32(vuzp1q_u32(ZXH_32(x), ZXH_32(y))); \
    const zxh_v hi = vreinterpretq_u64_u32(vuzp2q_u32(ZXH_32(x), ZXH_32(y)));
#else
#define ZXH_SPLIT(lo, hi, x, y)                                 \
    const uint32x4x2_t lo##_ = vuzpq_u32(ZXH_32(x), ZXH_32(y)); \
    const zxh_v lo = vreinterpretq_u64_u32(lo##_.val[0]);       \
    const zxh_v hi = vreinterpretq_u64_u32(lo##_.val[1]);
#endif
#elif defined(ZXH_WASM)
typedef v128_t zxh_v;
#define ZXH_W 16
#define ZXH_LOAD(p) wasm_v128_load(p)
#define ZXH_STORE(p, v) wasm_v128_store((p), (v))
#define ZXH_SET1(x) wasm_i64x2_splat((int64_t)(x))
#define ZXH_ADD(a, b) wasm_i64x2_add((a), (b))
#define ZXH_XOR(a, b) wasm_v128_xor((a), (b))
#define ZXH_LO(a, x, y) ZXH_ADD(a, wasm_u64x2_extmul_low_u32x4((x), (y)))
#define ZXH_HI(a, x, y) ZXH_ADD(a, wasm_u64x2_extmul_high_u32x4((x), (y)))
#define ZXH_SPLIT(lo, hi, x, y)                                \
    const zxh_v lo = wasm_i32x4_shuffle((x), (y), 0, 2, 4, 6); \
    const zxh_v hi = wasm_i32x4_shuffle((x), (y), 1, 3, 5, 7);
#elif defined(ZXH_LASX)
typedef __m256i zxh_v;
#define ZXH_W 32
#define ZXH_LOAD(p) __lasx_xvld((const void*)(p), 0)
#define ZXH_STORE(p, v) __lasx_xvst((v), (void*)(p), 0)
#define ZXH_SET1(x) __lasx_xvreplgr2vr_d((long int)(x))
#define ZXH_ADD(a, b) __lasx_xvadd_d((a), (b))
#define ZXH_XOR(a, b) __lasx_xvxor_v((a), (b))
/* The compiler computes the even and odd products once for both macros. */
#define ZXH_LO(a, x, y) \
    ZXH_ADD(a, __lasx_xvilvl_d(__lasx_xvmulwod_d_wu((x), (y)), __lasx_xvmulwev_d_wu((x), (y))))
#define ZXH_HI(a, x, y) \
    ZXH_ADD(a, __lasx_xvilvh_d(__lasx_xvmulwod_d_wu((x), (y)), __lasx_xvmulwev_d_wu((x), (y))))
#define ZXH_EVENS(a, x, y) __lasx_xvmaddwev_d_wu((a), (x), (y))
#define ZXH_ODDS(a, x, y) __lasx_xvmaddwod_d_wu((a), (x), (y))
#elif defined(ZXH_LSX)
typedef __m128i zxh_v;
#define ZXH_W 16
#define ZXH_LOAD(p) __lsx_vld((const void*)(p), 0)
#define ZXH_STORE(p, v) __lsx_vst((v), (void*)(p), 0)
#define ZXH_SET1(x) __lsx_vreplgr2vr_d((long int)(x))
#define ZXH_ADD(a, b) __lsx_vadd_d((a), (b))
#define ZXH_XOR(a, b) __lsx_vxor_v((a), (b))
#define ZXH_LO(a, x, y) \
    ZXH_ADD(a, __lsx_vilvl_d(__lsx_vmulwod_d_wu((x), (y)), __lsx_vmulwev_d_wu((x), (y))))
#define ZXH_HI(a, x, y) \
    ZXH_ADD(a, __lsx_vilvh_d(__lsx_vmulwod_d_wu((x), (y)), __lsx_vmulwev_d_wu((x), (y))))
#define ZXH_EVENS(a, x, y) __lsx_vmaddwev_d_wu((a), (x), (y))
#define ZXH_ODDS(a, x, y) __lsx_vmaddwod_d_wu((a), (x), (y))
#elif defined(ZXH_RVV)
/* A register of the size promised to the compiler, a pair with 256 bits; wider ones are only partly
 * used. */
#if __riscv_v_min_vlen >= 256 && __riscv_v_min_vlen < 512
typedef vuint64m2_t zxh_v;
typedef vuint64m4_t zxh_wide;
#define ZXH_W 64
#define ZXH_M(name) name##m2
#define ZXH_M_WIDE(name) name##m4
#define ZXH_CAST(from, to, x) __riscv_vreinterpret_v_##from##m2_##to##m2(x)
#define ZXH_TRUNC(x) __riscv_vlmul_trunc_v_u64m4_u64m2(x)
#define ZXH_FULL "m2, ta, ma\n"
#define ZXH_HALF "m1, ta, ma\n"
#define ZXH_MASK(p) __riscv_vlm_v_b16((p), 2 * ZXH_VL)
#else
typedef vuint64m1_t zxh_v;
typedef vuint64m2_t zxh_wide;
#if __riscv_v_min_vlen >= 512
#define ZXH_W 64
#else
#define ZXH_W 16
#endif
#define ZXH_M(name) name##m1
#define ZXH_M_WIDE(name) name##m2
#define ZXH_CAST(from, to, x) __riscv_vreinterpret_v_##from##m1_##to##m1(x)
#define ZXH_TRUNC(x) __riscv_vlmul_trunc_v_u64m2_u64m1(x)
#define ZXH_FULL "m1, ta, ma\n"
#define ZXH_HALF "mf2, ta, ma\n"
#define ZXH_MASK(p) __riscv_vlm_v_b32((p), 2 * ZXH_VL)
#endif
#define ZXH_VL (ZXH_W / 8)
#define ZXH_LOAD(p) ZXH_CAST(u8, u64, ZXH_M(__riscv_vle8_v_u8)((const uint8_t*)(p), ZXH_W))
#define ZXH_LOAD_WORDS(p) ZXH_M(__riscv_vle64_v_u64)((p), ZXH_VL)
#define ZXH_STORE(p, v) ZXH_M(__riscv_vse64_v_u64)((uint64_t*)(void*)(p), (v), ZXH_VL)
#define ZXH_SET1(x) ZXH_M(__riscv_vmv_v_x_u64)((x), ZXH_VL)
#define ZXH_ADD(a, b) ZXH_M(__riscv_vadd_vv_u64)((a), (b), ZXH_VL)
#define ZXH_32(x) ZXH_CAST(u64, u32, x)

/* Assembly, because gcc copies every register of the state. The one copy left is a vadd, cheaper
 * than vmv. */
ZXH_INLINE void zxh_column(const uint8_t* p, zxh_v* a, zxh_v* b, zxh_v* c, zxh_v* d, zxh_v* e,
                           zxh_v* f) {
    typedef struct {
        uint8_t x[5 * 64 + ZXH_W];
    } bytes;
    zxh_v x, y, al, ah, bl, bh, ch; /* al, ah: halves of a */
    const uint8_t* q;
    __asm__(
        /* the rows XORed with the input, each where its products are added */
        "li %[q], %[w]\n"
        "vsetvli zero, %[q], e8, " ZXH_FULL
        "vle8.v %[al], (%[p])\n"
        "addi %[q], %[p], 3 * 64\n"
        "vle8.v %[ah], (%[q])\n"
        "addi %[q], %[p], 4 * 64\n"
        "vle8.v %[x], (%[q])\n"
        "vxor.vv %[al], %[al], %[a]\n"
        "vxor.vv %[a], %[ah], %[d]\n"
        "addi %[q], %[p], 1 * 64\n"
        "vle8.v %[ah], (%[q])\n"
        "vxor.vv %[d], %[x], %[e]\n"
        "addi %[q], %[p], 2 * 64\n"
        "vle8.v %[x], (%[q])\n"
        "vxor.vv %[e], %[ah], %[b]\n"
        "addi %[q], %[p], 5 * 64\n"
        "vle8.v %[ah], (%[q])\n"
        "vxor.vv %[b], %[x], %[c]\n"
        "vxor.vv %[c], %[ah], %[f]\n"
        "vadd.vi %[f], %[al], 0\n"

        "vsetivli zero, %[vl], e32, " ZXH_HALF
        "vnsrl.wi %[x], %[d], 0\n"
        "vnsrl.wi %[y], %[c], 0\n"
        "vnsrl.wi %[al], %[f], 0\n"
        "vnsrl.wx %[ah], %[f], %[half]\n"
        "vwmaccu.vv %[f], %[x], %[y]\n"
        "vnsrl.wx %[x], %[d], %[half]\n"
        "vnsrl.wx %[y], %[c], %[half]\n"
        "vnsrl.wi %[bl], %[e], 0\n"
        "vnsrl.wx %[bh], %[e], %[half]\n"
        "vwmaccu.vv %[e], %[x], %[y]\n"
        "vnsrl.wi %[x], %[b], 0\n"
        "vnsrl.wi %[y], %[a], 0\n"
        "vnsrl.wx %[ch], %[b], %[half]\n"
        "vwmaccu.vv %[d], %[x], %[y]\n"
        "vnsrl.wx %[y], %[a], %[half]\n"
        "vwmaccu.vv %[b], %[al], %[bl]\n"
        "vwmaccu.vv %[a], %[ah], %[bh]\n"
        "vwmaccu.vv %[c], %[ch], %[y]\n"
        : [a] "+vr"(*a), [b] "+vr"(*b), [c] "+vr"(*c), [d] "+vr"(*d), [e] "+vr"(*e), [f] "+vr"(*f),
          [ah] "=&vr"(ah), [x] "=&vr"(x), [y] "=&vr"(y), [bl] "=&vr"(bl), [al] "=&vr"(al),
          [bh] "=&vr"(bh), [ch] "=&vr"(ch), [q] "=&r"(q)
        : [p] "r"(p), [half] "r"(32), [w] "i"(ZXH_W), [vl] "i"(ZXH_VL), "m"(*(const bytes*)p)
        : "vl", "vtype");
}

/* the lanes of the mask, packed */
ZXH_INLINE zxh_v zxh_pick(zxh_wide x, const uint8_t mask[2]) {
#if ZXH_W == 16
    if (mask[0] == 0xCC) x = ZXH_M_WIDE(__riscv_vslidedown_vx_u64)(x, 2, 2 * ZXH_VL);
#else
    x = ZXH_M_WIDE(__riscv_vcompress_vm_u64)(x, ZXH_MASK(mask), 2 * ZXH_VL);
#endif
    return ZXH_TRUNC(x);
}

ZXH_INLINE void zxh_join(uint64_t* j, zxh_v a, zxh_v b, zxh_v c, zxh_v d, zxh_v e, zxh_v f) {
    const uint8_t lo[2] = {0x33, 0x33}, hi[2] = {0xCC, 0xCC};
    const zxh_v x = ZXH_ADD(ZXH_ADD(b, d), f), y = ZXH_ADD(ZXH_ADD(a, c), e);
    zxh_wide t = ZXH_M_WIDE(__riscv_vwmulu_vv_u64)(ZXH_32(a), ZXH_32(d), 2 * ZXH_VL);
    t = ZXH_M_WIDE(__riscv_vwmaccu_vv_u64)(t, ZXH_32(c), ZXH_32(f), 2 * ZXH_VL);
    t = ZXH_M_WIDE(__riscv_vwmaccu_vv_u64)(t, ZXH_32(e), ZXH_32(b), 2 * ZXH_VL);
    ZXH_STORE(j, ZXH_ADD(x, zxh_pick(t, hi)));
    ZXH_STORE(j + 8, ZXH_ADD(y, zxh_pick(t, lo)));
}
#endif

#if defined(ZXH_LASX) || defined(ZXH_LSX)
/* ZXH_LOAD in assembly, volatile: gcc would change the order of the reads and prefetches. */
ZXH_INLINE zxh_v zxh_read(const uint8_t* p) {
    typedef struct {
        uint8_t b[ZXH_W];
    } bytes; /* what the assembly reads, of any alignment */
    zxh_v v;
#if defined(ZXH_LASX)
    __asm__ volatile("xvld %u0, %1" : "=f"(v) : "m"(*(const bytes*)p));
#else
    __asm__ volatile("vld %w0, %1" : "=f"(v) : "m"(*(const bytes*)p));
#endif
    return v;
}
#endif

#if defined(ZXH_W)
/* One named variable per register: gcc keeps an array in memory. ZXH_COLS lists the registers at
 * the same place in the six 64-byte rows. */
/* clang-format off */
#  if ZXH_W == 64
#    define ZXH_REGS(F) F(0) F(1) F(2) F(3) F(4) F(5)
#    define ZXH_COLS(F) F(0, 1, 2, 3, 4, 5)
#  elif ZXH_W == 32
#    define ZXH_REGS(F) F(0) F(1) F(2) F(3) F(4) F(5) F(6) F(7) F(8) F(9) F(10) F(11)
#    define ZXH_COLS(F) F(0, 2, 4, 6, 8, 10) F(1, 3, 5, 7, 9, 11)
#  else
#    define ZXH_REGS(F) F(0) F(1) F(2) F(3) F(4) F(5) F(6) F(7) F(8) F(9) F(10) F(11) \
                        F(12) F(13) F(14) F(15) F(16) F(17) F(18) F(19) F(20) F(21) F(22) F(23)
#    define ZXH_COLS(F) F(0, 4, 8, 12, 16, 20) F(1, 5, 9, 13, 17, 21) \
                        F(2, 6, 10, 14, 18, 22) F(3, 7, 11, 15, 19, 23)
#  endif
#  if !defined(ZXH_LOAD_WORDS) /* aligned */
#    define ZXH_LOAD_WORDS(p) ZXH_LOAD(p)
#  endif
#  define ZXH_INIT(i) zxh_v v##i = ZXH_ADD(ZXH_LOAD_WORDS(zxh_k + ZXH_W / 8 * i), vs);
#  define ZXH_GET(i) zxh_v v##i = ZXH_LOAD_WORDS(a + ZXH_W / 8 * i);
#  define ZXH_PUT(i) ZXH_STORE((uint8_t*)a + ZXH_W * i, v##i);
#  define ZXH_IN(i) ZXH_XOR(v##i, ZXH_LOAD(p + ZXH_W * i))
/* The three pairs are independent. Last to first gives fewer spills on Arm. */
#  if defined(__aarch64__)
#    define ZXH_ORDER(P, Q, R) R Q P
#  else
#    define ZXH_ORDER(P, Q, R) P Q R
#  endif
/* Each product is added to a row of the next pair. With its own row, constant data would drive low
 * halves to zero, where two flipped bits can cancel. */
#  if defined(ZXH_SPLIT)
/* These multiply halves of registers, not of lanes: two columns at once, their halves gathered. */
#    define ZXH_MIX(a, b, A, B, x, y, X, Y, nx, ny, NX, NY)       \
        {                                                         \
            ZXH_SPLIT(xl, xh, x, X)                               \
            ZXH_SPLIT(yl, yh, y, Y)                               \
            v##a = ZXH_LO(ny, xh, yh); v##A = ZXH_HI(NY, xh, yh); \
            v##b = ZXH_LO(nx, xl, yl); v##B = ZXH_HI(NX, xl, yl); \
        }
#    define ZXH_STEP(a, b, c, d, e, f, A, B, C, D, E, F)                  \
        {                                                                 \
            const zxh_v x0 = ZXH_IN(a), y0 = ZXH_IN(b), x1 = ZXH_IN(c);   \
            const zxh_v y1 = ZXH_IN(d), x2 = ZXH_IN(e), y2 = ZXH_IN(f);   \
            const zxh_v X0 = ZXH_IN(A), Y0 = ZXH_IN(B), X1 = ZXH_IN(C);   \
            const zxh_v Y1 = ZXH_IN(D), X2 = ZXH_IN(E), Y2 = ZXH_IN(F);   \
            ZXH_ORDER(ZXH_MIX(a, b, A, B, x0, y0, X0, Y0, x1, y1, X1, Y1), \
                      ZXH_MIX(c, d, C, D, x1, y1, X1, Y1, x2, y2, X2, Y2), \
                      ZXH_MIX(e, f, E, F, x2, y2, X2, Y2, x0, y0, X0, Y0)) \
        }
#    define ZXH_STEPS                                         \
        ZXH_STEP(0, 4, 8, 12, 16, 20, 1, 5, 9, 13, 17, 21)   \
        ZXH_STEP(2, 6, 10, 14, 18, 22, 3, 7, 11, 15, 19, 23)
#  elif defined(ZXH_LASX) || defined(ZXH_LSX)
/* The whole stride is read first, in the order of the addresses, each line with its prefetch:
 * faster from memory. */
#    define ZXH_READ(i)                                      \
        if (ZXH_W * i % 64 == 0) ZXH_FETCH_AT(q, ZXH_W * i); \
        const zxh_v n##i = ZXH_XOR(v##i, zxh_read(p + ZXH_W * i));
#    define ZXH_STEP(a, b, c, d, e, f)                                         \
        v##b = ZXH_EVENS(n##c, n##a, n##b); v##a = ZXH_ODDS(n##d, n##a, n##b); \
        v##d = ZXH_EVENS(n##e, n##c, n##d); v##c = ZXH_ODDS(n##f, n##c, n##d); \
        v##f = ZXH_EVENS(n##a, n##e, n##f); v##e = ZXH_ODDS(n##b, n##e, n##f);
#    define ZXH_STEPS                                        \
        {                                                    \
            const uintptr_t q = (uintptr_t)p + ZXH_PREFETCH; \
            ZXH_REGS(ZXH_READ)                               \
            ZXH_COLS(ZXH_STEP)                               \
        }
#  elif defined(ZXH_RVV)
#    define ZXH_STEP(a, b, c, d, e, f) \
        zxh_column(p + ZXH_W * a, &v##a, &v##b, &v##c, &v##d, &v##e, &v##f);
#    define ZXH_STEPS ZXH_COLS(ZXH_STEP)
#  else
/* Even products first: the other way, gcc keeps a register of the state in memory with AVX2. */
#    define ZXH_STEP(a, b, c, d, e, f)                                          \
        {                                                                       \
            const zxh_v x0 = ZXH_IN(a), y0 = ZXH_IN(b), x1 = ZXH_IN(c);         \
            const zxh_v y1 = ZXH_IN(d), x2 = ZXH_IN(e), y2 = ZXH_IN(f);         \
            ZXH_ORDER(v##b = ZXH_EVENS(x1, x0, y0); v##a = ZXH_ODDS(y1, x0, y0); \
                      , v##d = ZXH_EVENS(x2, x1, y1); v##c = ZXH_ODDS(y2, x1, y1); \
                      , v##f = ZXH_EVENS(x0, x2, y2); v##e = ZXH_ODDS(y0, x2, y2);) \
        }
#    define ZXH_STEPS ZXH_COLS(ZXH_STEP)
#  endif
#  if defined(ZXH_RVV)
#    define ZXH_JOIN(a, b, c, d, e, f) zxh_join(j + ZXH_VL * a, v##a, v##b, v##c, v##d, v##e, v##f);
#  else
#  if defined(ZXH_LASX) || defined(ZXH_LSX)
/* zxh_reduce() in registers, a pair of lanes a multiply. */
#    if defined(ZXH_LASX)
#      define ZXH_SWAP(x) __lasx_xvshuf4i_w((x), 0x4e)
#      define ZXH_MULQ(x, y) __lasx_xvmulwev_q_du((x), (y))
#    else
#      define ZXH_SWAP(x) __lsx_vshuf4i_w((x), 0x4e)
#      define ZXH_MULQ(x, y) __lsx_vmulwev_q_du((x), (y))
#    endif
#    define ZXH_OUT(i, x)                                                                \
        {                                                                                \
            const zxh_v u = ZXH_XOR(x, ZXH_SWAP(ZXH_LOAD_WORDS(zxh_k + ZXH_W / 8 * i))); \
            const zxh_v m = ZXH_XOR(ZXH_MULQ(u, ZXH_SWAP(u)), u);                        \
            rx = ZXH_XOR(rx, m);                                                         \
            ra = ZXH_ADD(ra, m);                                                         \
        }
#  else
#    define ZXH_OUT(i, x) ZXH_STORE((uint8_t*)j + ZXH_W * i, x);
#  endif
#  define ZXH_JOIN(a, b, c, d, e, f)                                      \
      {                                                                   \
          zxh_v x = ZXH_ADD(ZXH_ADD(v##b, v##d), v##f);                   \
          zxh_v y = ZXH_ADD(ZXH_ADD(v##a, v##c), v##e);                   \
          x = ZXH_HI(ZXH_HI(ZXH_HI(x, v##a, v##d), v##c, v##f), v##e, v##b); \
          y = ZXH_LO(ZXH_LO(ZXH_LO(y, v##a, v##d), v##c, v##f), v##e, v##b); \
          ZXH_OUT(a, x)                                                   \
          ZXH_OUT(b, y)                                                   \
      }
#  endif
/* clang-format on */
#else
/* n plus the product of the low / high halves of x and y */
ZXH_INLINE uint64_t zxh_lo(uint64_t n, uint64_t x, uint64_t y) {
    return n + (uint64_t)(uint32_t)x * (uint32_t)y;
}
ZXH_INLINE uint64_t zxh_hi(uint64_t n, uint64_t x, uint64_t y) { return n + (x >> 32) * (y >> 32); }
/* By columns: the six lanes that depend on each other fit in registers, so that nothing but the
 * state goes through memory. */
ZXH_INLINE void zxh_step(uint64_t* a, const uint8_t* p) {
    uint64_t t[ZXH_LANES];
    int k;
    p = zxh_align(p, sizeof t, t);
    for (k = 0; k < 8; k++, p += 8) {
        const uint64_t x0 = a[k] ^ zxh_word(p), y0 = a[k + 8] ^ zxh_word(p + 64);
        const uint64_t x1 = a[k + 16] ^ zxh_word(p + 128), y1 = a[k + 24] ^ zxh_word(p + 192);
        const uint64_t x2 = a[k + 32] ^ zxh_word(p + 256), y2 = a[k + 40] ^ zxh_word(p + 320);
        a[k] = zxh_hi(y1, x0, y0);
        a[k + 8] = zxh_lo(x1, x0, y0);
        a[k + 16] = zxh_hi(y2, x1, y1);
        a[k + 24] = zxh_lo(x2, x1, y1);
        a[k + 32] = zxh_hi(y0, x2, y2);
        a[k + 40] = zxh_lo(x0, x2, y2);
    }
}
ZXH_INLINE void zxh_join(uint64_t* j, const uint64_t* a) {
    int i, k;
    for (k = 0; k < 8; k++) {
        j[k] = a[8 + k] + a[24 + k] + a[40 + k];
        j[8 + k] = a[k] + a[16 + k] + a[32 + k];
    }
    for (i = 0; i < ZXH_LANES; i += 16) {
        const uint64_t* const x = a + i;
        const uint64_t* const y = a + 8 + (i == 32 ? 0 : i + 16);
        for (k = 0; k < 8; k += 2) {
            j[k] = zxh_lo(j[k], x[k + 1], y[k + 1]);
            j[k + 1] = zxh_hi(j[k + 1], x[k + 1], y[k + 1]);
            j[8 + k] = zxh_lo(j[8 + k], x[k], y[k]);
            j[9 + k] = zxh_hi(j[9 + k], x[k], y[k]);
        }
    }
}
#endif

/* Software prefetch distance in bytes, 0 for none. Speed only: it never faults.
 * In strides coefficient. */
#if !defined(ZXH_PREFETCH)
#if defined(__AVX512F__)
#define ZXH_PREFETCH (ZXH_STRIDE * 8)
#elif defined(ZXH_LASX) || defined(ZXH_LSX)
#define ZXH_PREFETCH (ZXH_STRIDE * 1)
#elif defined(ZXH_AVX2)
#define ZXH_PREFETCH (ZXH_STRIDE * 2)
#elif defined(ZXH_SVE2)
#define ZXH_PREFETCH (ZXH_STRIDE * 16)
#else
#define ZXH_PREFETCH 0
#endif
#endif
#if ZXH_PREFETCH > 0 && defined(ZXH_W) && defined(__AVX512F__)
#define ZXH_FETCH(q) _mm_prefetch((const char*)(q), _MM_HINT_T0)
#elif defined(ZXH_LASX) || defined(ZXH_LSX) /* used by ZXH_STEPS */
#if ZXH_PREFETCH > 0
#define ZXH_FETCH_AT(q, i) __asm__ volatile("preld 0, %0, %1" : : "r"(q), "I"(i))
#else
#define ZXH_FETCH_AT(q, i) ((void)(q))
#endif
#elif ZXH_PREFETCH > 0 && defined(ZXH_W) && defined(__GNUC__)
#define ZXH_FETCH(q) __builtin_prefetch((const void*)(q))
#endif
#if defined(ZXH_FETCH)
/* Not past the last stride, but with AVX-512 */
ZXH_INLINE void zxh_prefetch(const uint8_t* p, const uint8_t* last) {
    uintptr_t q = (uintptr_t)p + ZXH_PREFETCH;
    int i;
#if defined(ZXH_AVX512)
    (void)last;
#else
    if (q > (uintptr_t)last) q = (uintptr_t)last;
#endif
    for (i = 0; i < ZXH_STRIDE; i += 64) ZXH_FETCH(q + (uintptr_t)i);
}
#else
#define zxh_prefetch(p, last) ((void)0)
#endif

/* s[2] for zxh_mid. The last block counts twice: with weight 2, a word read again loses a bit. */
ZXH_INLINE uint64_t zxh_sum(const uint8_t* p, size_t len) {
    const uint8_t* const last = p + len - 64;
    uint64_t t = 0;
    int i;
#if defined(ZXH_W)
    uint64_t w[ZXH_W / 8];
    zxh_v v = ZXH_LOAD(last);
    for (i = ZXH_W; i < 64; i += ZXH_W) v = ZXH_ADD(v, ZXH_LOAD(last + i));
    v = ZXH_ADD(v, v);
    for (; p < last; p += 64) {
        zxh_v b = ZXH_LOAD(p);
        for (i = ZXH_W; i < 64; i += ZXH_W) b = ZXH_ADD(b, ZXH_LOAD(p + i));
        v = ZXH_ADD(v, b);
    }
    ZXH_STORE((uint8_t*)w, v);
    for (i = 0; i < ZXH_W / 8; i++) t += w[i];
#else
    for (i = 0; i < 64; i += 8) t += 2 * zxh_le64(last + i);
    for (; p < last; p += 64) { /* unrolled by hand: gcc -O2 does not */
        const uint64_t a = zxh_word(p) + zxh_word(p + 8);
        const uint64_t b = zxh_word(p + 16) + zxh_word(p + 24);
        const uint64_t c = zxh_word(p + 32) + zxh_word(p + 40);
        const uint64_t d = zxh_word(p + 48) + zxh_word(p + 56);
        t += (a + b) + (c + d);
    }
#endif
    return t;
}

/* zxh_mid(), and s[2] if sum is set. */
#if defined(ZXH_LASX)
/* The chains in the lanes of x (low halves of the products) and y (high halves), in the order
 * 0, 2, 1, 3. */
#define ZXH_EVEN4(a, b) __lasx_xvilvl_d((b), (a))
#define ZXH_ODD4(a, b) __lasx_xvilvh_d((b), (a))
/* the four lanes of v into lane 0 */
#define ZXH_ALL4(op, v)                       \
    {                                         \
        v = op(v, __lasx_xvpermi_d(v, 0x4e)); \
        v = op(v, __lasx_xvbsrl_v(v, 8));     \
    }
ZXH_INLINE void zxh_mids(uint64_t s[3], const uint64_t* k, const uint8_t* p, size_t len,
                         uint64_t seed, int sum) {
    const uint8_t* const last = p + len - 64;
    const zxh_v vs = ZXH_SET1(seed);
    const zxh_v k0 = ZXH_LOAD(k), k1 = ZXH_LOAD(k + 4), k2 = ZXH_LOAD(k + 8), k3 = ZXH_LOAD(k + 12);
    zxh_v x = ZXH_ADD(ZXH_EVEN4(k0, k1), vs), y = ZXH_ADD(ZXH_ODD4(k0, k1), vs);
    zxh_v l0 = ZXH_LOAD(p), l1 = ZXH_LOAD(p + 32), t = ZXH_ADD(l0, l1);
    zxh_v a = ZXH_XOR(ZXH_EVEN4(l0, l1), x), b = ZXH_XOR(ZXH_ODD4(l0, l1), y);
    x = ZXH_XOR(__lasx_xvmul_d(a, b), a);
    y = ZXH_ADD(__lasx_xvmuh_du(a, b), b);
    p += 64;
    do {
        l0 = ZXH_LOAD(p);
        l1 = ZXH_LOAD(p + 32);
        t = ZXH_ADD(t, ZXH_ADD(l0, l1));
        a = ZXH_XOR(ZXH_EVEN4(l0, l1), x);
        b = ZXH_XOR(ZXH_ODD4(l0, l1), y);
        x = __lasx_xvmul_d(a, b);
        y = __lasx_xvmuh_du(a, b);
        p += 64;
    } while (p < last);
    l0 = ZXH_LOAD(last);
    l1 = ZXH_LOAD(last + 32);
    a = ZXH_XOR(ZXH_EVEN4(l0, l1), x);
    b = ZXH_XOR(ZXH_ODD4(l0, l1), y);
    x = __lasx_xvmul_d(a, b);
    y = __lasx_xvmuh_du(a, b);
    a = ZXH_XOR(x, ZXH_EVEN4(k2, k3));
    b = ZXH_XOR(y, ZXH_ODD4(k2, k3));
    x = ZXH_XOR(__lasx_xvmul_d(a, b), a);
    y = ZXH_XOR(__lasx_xvmuh_du(a, b), b);
    ZXH_ALL4(ZXH_XOR, x)
    ZXH_ALL4(ZXH_ADD, y)
    s[0] ^= (uint64_t)__lasx_xvpickve2gr_du(x, 0);
    s[1] += (uint64_t)__lasx_xvpickve2gr_du(y, 0);
    if (sum) { /* the last block twice */
        l0 = ZXH_ADD(l0, l1);
        t = ZXH_ADD(t, ZXH_ADD(l0, l0));
        ZXH_ALL4(ZXH_ADD, t)
        s[2] = (uint64_t)__lasx_xvpickve2gr_du(t, 0);
    }
}
#elif defined(ZXH_LSX)
/* Chains 0 and 1 in x0 and y0, 2 and 3 in x1 and y1. */
#define ZXH_EVEN2(a, b) __lsx_vilvl_d((b), (a))
#define ZXH_ODD2(a, b) __lsx_vilvh_d((b), (a))
#define ZXH_ROUND2(q, first)                                                                 \
    {                                                                                        \
        const zxh_v l0 = ZXH_LOAD(q), l1 = ZXH_LOAD((q) + 16);                               \
        const zxh_v l2 = ZXH_LOAD((q) + 32), l3 = ZXH_LOAD((q) + 48);                        \
        const zxh_v a0 = ZXH_XOR(ZXH_EVEN2(l0, l1), x0), b0 = ZXH_XOR(ZXH_ODD2(l0, l1), y0); \
        const zxh_v a1 = ZXH_XOR(ZXH_EVEN2(l2, l3), x1), b1 = ZXH_XOR(ZXH_ODD2(l2, l3), y1); \
        u = ZXH_ADD(ZXH_ADD(l0, l1), ZXH_ADD(l2, l3));                                       \
        t = ZXH_ADD(t, u);                                                                   \
        x0 = __lsx_vmul_d(a0, b0);                                                           \
        y0 = __lsx_vmuh_du(a0, b0);                                                          \
        x1 = __lsx_vmul_d(a1, b1);                                                           \
        y1 = __lsx_vmuh_du(a1, b1);                                                          \
        if (first) {                                                                         \
            x0 = ZXH_XOR(x0, a0);                                                            \
            y0 = ZXH_ADD(y0, b0);                                                            \
            x1 = ZXH_XOR(x1, a1);                                                            \
            y1 = ZXH_ADD(y1, b1);                                                            \
        }                                                                                    \
    }
ZXH_INLINE void zxh_mids(uint64_t s[3], const uint64_t* k, const uint8_t* p, size_t len,
                         uint64_t seed, int sum) {
    const uint8_t* const last = p + len - 64;
    const zxh_v vs = ZXH_SET1(seed);
    const zxh_v k0 = ZXH_LOAD(k), k1 = ZXH_LOAD(k + 2), k2 = ZXH_LOAD(k + 4), k3 = ZXH_LOAD(k + 6);
    zxh_v x0 = ZXH_ADD(ZXH_EVEN2(k0, k1), vs), y0 = ZXH_ADD(ZXH_ODD2(k0, k1), vs);
    zxh_v x1 = ZXH_ADD(ZXH_EVEN2(k2, k3), vs), y1 = ZXH_ADD(ZXH_ODD2(k2, k3), vs);
    const zxh_v k4 = ZXH_LOAD(k + 8), k5 = ZXH_LOAD(k + 10);
    const zxh_v k6 = ZXH_LOAD(k + 12), k7 = ZXH_LOAD(k + 14);
    zxh_v t = ZXH_SET1(0), u, a, b, c, d;
    ZXH_ROUND2(p, 1)
    p += 64;
    do {
        ZXH_ROUND2(p, 0)
        p += 64;
    } while (p < last);
    ZXH_ROUND2(last, 0)
    a = ZXH_XOR(x0, ZXH_EVEN2(k4, k5));
    b = ZXH_XOR(y0, ZXH_ODD2(k4, k5));
    c = ZXH_XOR(x1, ZXH_EVEN2(k6, k7));
    d = ZXH_XOR(y1, ZXH_ODD2(k6, k7));
    x0 = ZXH_XOR(ZXH_XOR(__lsx_vmul_d(a, b), a), ZXH_XOR(__lsx_vmul_d(c, d), c));
    y0 = ZXH_ADD(ZXH_XOR(__lsx_vmuh_du(a, b), b), ZXH_XOR(__lsx_vmuh_du(c, d), d));
    x0 = ZXH_XOR(x0, __lsx_vbsrl_v(x0, 8));
    y0 = ZXH_ADD(y0, __lsx_vbsrl_v(y0, 8));
    s[0] ^= (uint64_t)__lsx_vpickve2gr_du(x0, 0);
    s[1] += (uint64_t)__lsx_vpickve2gr_du(y0, 0);
    if (sum) { /* the last block twice */
        t = ZXH_ADD(t, u);
        t = ZXH_ADD(t, __lsx_vbsrl_v(t, 8));
        s[2] = (uint64_t)__lsx_vpickve2gr_du(t, 0);
    }
}
#else
ZXH_INLINE void zxh_mids(uint64_t s[3], const uint64_t* k, const uint8_t* p, size_t len,
                         uint64_t seed, int sum) {
    if (sum) s[2] = zxh_sum(p, len);
    zxh_mid(s, k, p, len, seed);
}
#endif

/* From the joined lanes to the pair s. */
ZXH_INLINE void zxh_reduce(uint64_t s[2], const uint64_t j[ZXH_JOINED]) {
    const uint64_t* const k = zxh_keys();
    int i;
    for (i = 0; i < ZXH_JOINED; i += 2) zxh_absorb(s, j[i] ^ k[i + 1], j[i + 1] ^ k[i]);
}

/* From the registers of the state to the pair s. */
#if defined(ZXH_LASX)
#define ZXH_FOLD(s)                                                                              \
    {                                                                                            \
        zxh_v rx = ZXH_SET1(0), ra = rx;                                                         \
        ZXH_COLS(ZXH_JOIN)                                                                       \
        s[0] ^= (uint64_t)__lasx_xvpickve2gr_du(rx, 0) ^ (uint64_t)__lasx_xvpickve2gr_du(rx, 2); \
        s[1] += (uint64_t)__lasx_xvpickve2gr_du(ra, 1) + (uint64_t)__lasx_xvpickve2gr_du(ra, 3); \
    }
#elif defined(ZXH_LSX)
#define ZXH_FOLD(s)                                   \
    {                                                 \
        zxh_v rx = ZXH_SET1(0), ra = rx;              \
        ZXH_COLS(ZXH_JOIN)                            \
        s[0] ^= (uint64_t)__lsx_vpickve2gr_du(rx, 0); \
        s[1] += (uint64_t)__lsx_vpickve2gr_du(ra, 1); \
    }
#elif defined(ZXH_W)
#define ZXH_FOLD(s)             \
    {                           \
        uint64_t j[ZXH_JOINED]; \
        ZXH_COLS(ZXH_JOIN)      \
        zxh_reduce(s, j);       \
    }
#endif

/* len > ZXH_MID_MAX. */
ZXH_INLINE void zxh_long(uint64_t s[2], const uint8_t* p, size_t len, uint64_t seed) {
    const uint8_t* const last = p + len - ZXH_STRIDE;
#if defined(ZXH_W)
    const zxh_v vs = ZXH_SET1(seed);
    ZXH_REGS(ZXH_INIT)
    do {
        zxh_prefetch(p, last);
        ZXH_STEPS
        p += ZXH_STRIDE;
    } while (p < last);
    p = last;
    ZXH_STEPS
    ZXH_FOLD(s)
#else
    uint64_t a[ZXH_LANES], j[ZXH_JOINED];
    int i;
    for (i = 0; i < ZXH_LANES; i++) a[i] = zxh_k[i] + seed;
    do {
        zxh_step(a, p);
        p += ZXH_STRIDE;
    } while (p < last);
    zxh_step(a, last);
    zxh_join(j, a);
    zxh_reduce(s, j);
#endif
}

/* Out of line, so that short calls do not save registers for the loops. */
ZXH_NOINLINE uint64_t zxh_mid64(const uint8_t* p, size_t len, uint64_t seed) {
    const uint64_t* const k = zxh_keys();
    uint64_t s[3] = {0, 0, 0}, t[ZXH_MID_MAX / 8];
    p = zxh_align(p, len, t);
    zxh_mids(s, k, p, len, seed, 0);
    return zxh_end64(s, k, len, seed);
}
ZXH_NOINLINE zxh128_t zxh_mid128(const uint8_t* p, size_t len, uint64_t seed) {
    const uint64_t* const k = zxh_keys();
    uint64_t s[3] = {0, 0, 0}, t[ZXH_MID_MAX / 8];
    p = zxh_align(p, len, t);
    zxh_mids(s, k, p, len, seed, 1);
    return zxh_end128(s, k, len, seed);
}

/* Out of line for the same reason. gcc's first scheduling pass causes spills. */
#if defined(__aarch64__) && defined(__GNUC__) && !defined(__clang__)
#define ZXH_NOSCHED __attribute__((optimize("no-schedule-insns")))
#else
#define ZXH_NOSCHED
#endif
ZXH_NOSCHED ZXH_NOINLINE uint64_t zxh_long64(const uint8_t* p, size_t len, uint64_t seed) {
    uint64_t s[3] = {0, 0, 0};
    zxh_long(s, p, len, seed);
    return zxh_end64(s, zxh_keys(), len, seed);
}
ZXH_NOSCHED ZXH_NOINLINE zxh128_t zxh_long128(const uint8_t* p, size_t len, uint64_t seed) {
    uint64_t s[3] = {0, 0, 0};
    zxh_long(s, p, len, seed);
    return zxh_end128(s, zxh_keys(), len, seed);
}

/**
 * @brief 64-bit hash.
 * @param p    Data; may be NULL when @p len is 0. No alignment is required.
 * @param len  Size in bytes.
 * @param seed Any value; another seed gives an unrelated result.
 * @return The hash, the same on every platform and backend. Up to 8 bytes, two inputs of the same
 *         length never have the same one for a given seed.
 */
static inline uint64_t zxh64(const void* p, size_t len, uint64_t seed) {
    const uint64_t* const k = zxh_keys();
    if (len <= 16) return zxh_small(k, (const uint8_t*)p, len, seed).lo;
    if (len <= ZXH_SHORT_MAX) {
        uint64_t s[3] = {0, 0, 0};
        zxh_short(s, k, (const uint8_t*)p, len, seed);
        return zxh_end64(s, k, len, seed);
    }
    if (len <= ZXH_MID_MAX) return zxh_mid64((const uint8_t*)p, len, seed);
    return zxh_long64((const uint8_t*)p, len, seed);
}

/**
 * @brief 128-bit hash, for fewer accidental collisions. No harder to attack than zxh64().
 * @param p    Data; may be NULL when @p len is 0.
 * @param len  Size in bytes.
 * @param seed Any value.
 * @return Both halves of the hash; the low one is zxh64().
 */
static inline zxh128_t zxh128(const void* p, size_t len, uint64_t seed) {
    const uint64_t* const k = zxh_keys();
    if (len <= 16) return zxh_small(k, (const uint8_t*)p, len, seed);
    if (len <= ZXH_SHORT_MAX) {
        uint64_t s[3] = {0, 0, 0};
        zxh_short(s, k, (const uint8_t*)p, len, seed);
        return zxh_end128(s, k, len, seed);
    }
    if (len <= ZXH_MID_MAX) return zxh_mid128((const uint8_t*)p, len, seed);
    return zxh_long128((const uint8_t*)p, len, seed);
}

/**
 * @brief 32-bit hash: the two halves of zxh64() XORed.
 * @param p    Data; may be NULL when @p len is 0.
 * @param len  Size in bytes.
 * @param seed Any value.
 * @return The hash.
 */
static inline uint32_t zxh32(const void* p, size_t len, uint64_t seed) {
    const uint64_t h = zxh64(p, len, seed);
    return (uint32_t)(h ^ (h >> 32));
}

/**
 * @defgroup streaming Streaming
 * @brief The same hashes for data that arrives in pieces.
 *
 * zxh_init(), any number of zxh_update(), then a digest. When the data is already in memory, the
 * one-shot functions are faster.
 * @{
 */
/* zxh_init() puts the lanes at a 64-byte boundary: else the speed depends on where the state is.
 * Not on RISC-V, where it only costs. */
#if !defined(__riscv)
#define ZXH_STATE_PAD 7
#define ZXH_A(st) ((st)->w + (st)->skip)
#else
#define ZXH_STATE_PAD 0
#define ZXH_A(st) ((st)->w)
#endif
/** @brief Streaming state, about 1.2 KB. No allocation; may be copied. The fields are private. */
typedef struct {
    /** Lanes, then the last stride absorbed and the pending bytes. */
    uint64_t w[ZXH_STATE_PAD + ZXH_LANES + ZXH_STRIDE / 4];
    uint64_t len;  /**< Bytes received. */
    uint64_t seed; /**< Seed given to zxh_init(). */
#if ZXH_STATE_PAD
    uint64_t skip; /**< Words of w before the lanes. */
#endif
} zxh_state_t;

/* x / ZXH_STRIDE, which is 128 * 3, by a multiplication: some compilers would divide. */
ZXH_INLINE uint64_t zxh_whole(uint64_t x) {
    uint64_t lo, hi;
    zxh_mul(x >> 7, 0xAAAAAAAAAAAAAAABULL, &lo, &hi);
    (void)lo;
    return hi >> 1;
}

/* Pending bytes. A full stride waits for the next byte: the last one is absorbed differently. */
ZXH_INLINE size_t zxh_pending(const zxh_state_t* st) {
    return st->len ? (size_t)(st->len - 1 - zxh_whole(st->len - 1) * ZXH_STRIDE) + 1 : 0;
}

/* Absorbs n > 0 strides: the one at p, then those from rest on. In one call, so that the state is
 * loaded and stored once. */
ZXH_NOSCHED ZXH_NOINLINE void zxh_strides(uint64_t* a, const uint8_t* p, const uint8_t* rest,
                                          size_t n) {
#if defined(ZXH_W)
    ZXH_REGS(ZXH_GET)
    for (;;) {
#if defined(ZXH_AVX512) /* slower on the others, from the cache */
        zxh_prefetch(p, p);
#endif
        ZXH_STEPS
        if (--n == 0) break;
        p = rest;
        rest += ZXH_STRIDE;
    }
    ZXH_REGS(ZXH_PUT)
#else
    zxh_step(a, p);
    n--;
    p = rest;
    /* The copy cannot overlap p, so that clang vectorizes where it may; not worth it when short. */
    if (n >= 8) {
        uint64_t b[ZXH_LANES];
        ZXH_MEMCPY(b, a, sizeof b);
        for (; n; n--, p += ZXH_STRIDE) zxh_step(b, p);
        ZXH_MEMCPY(a, b, sizeof b);
    }
    for (; n; n--, p += ZXH_STRIDE) zxh_step(a, p);
#endif
}

/* The hash of everything received so far. The high half is only right if sum is set. */
ZXH_NOINLINE zxh128_t zxh_finish(const zxh_state_t* st, int sum) {
    uint64_t s[3] = {0, 0, 0};
    const size_t n = zxh_pending(st);
    const uint64_t* const lanes = ZXH_A(st);
    const uint8_t* const buf = (const uint8_t*)(const void*)(lanes + ZXH_LANES);
    if (st->len <= 16) return zxh_small(zxh_k, buf + ZXH_STRIDE, n, st->seed);
    if (st->len <= ZXH_SHORT_MAX) {
        zxh_short(s, zxh_k, buf + ZXH_STRIDE, n, st->seed);
    } else if (st->len <= ZXH_MID_MAX) { /* buf still holds everything, the pending bytes last */
        const size_t len = (size_t)st->len;
        const uint8_t* const p = buf + ZXH_STRIDE + n - len;
        zxh_mids(s, zxh_k, p, len, st->seed, sum);
    } else {
        const uint8_t* const p = buf + n; /* the last ZXH_STRIDE bytes received */
#if defined(ZXH_W)
        const uint64_t* const a = lanes;
        ZXH_REGS(ZXH_GET)
        ZXH_STEPS
        ZXH_FOLD(s)
#else
        uint64_t a[ZXH_LANES], j[ZXH_JOINED];
        ZXH_MEMCPY(a, lanes, sizeof a);
        zxh_step(a, p);
        zxh_join(j, a);
        zxh_reduce(s, j);
#endif
    }
    return zxh_end128(s, zxh_k, st->len, st->seed);
}

/**
 * @brief Starts a hash, or starts over with a state already used.
 * @param st   State to set up; its previous contents do not matter.
 * @param seed Same meaning as for zxh64().
 */
static inline void zxh_init(zxh_state_t* st, uint64_t seed) {
    uint64_t* a;
    int i;
#if ZXH_STATE_PAD
    st->skip = (0 - (uintptr_t)st->w) % 64 / 8;
#endif
    a = ZXH_A(st);
    for (i = 0; i < ZXH_LANES; i++) a[i] = zxh_k[i] + seed;
    st->len = 0;
    st->seed = seed;
}

/* Copies n <= ZXH_STRIDE bytes in line: a library call can cost more than the copy. */
ZXH_INLINE void zxh_copy(uint8_t* d, const uint8_t* s, size_t n) {
#if defined(ZXH_STRICT_ALIGN) /* byte by byte in line */
    ZXH_MEMCPY(d, s, n);
#else
    size_t i;
    if (n >= 32) { /* both ends as they come, the rest at 32-byte boundaries */
        ZXH_MEMCPY(d, s, 32);
        for (i = 32 - (size_t)((uintptr_t)d & 31); i + 32 < n; i += 32)
            ZXH_MEMCPY(d + i, s + i, 32);
        ZXH_MEMCPY(d + n - 32, s + n - 32, 32);
    } else if (n >= 16) {
        ZXH_MEMCPY(d, s, 16);
        ZXH_MEMCPY(d + n - 16, s + n - 16, 16);
    } else if (n >= 8) {
        ZXH_MEMCPY(d, s, 8);
        ZXH_MEMCPY(d + n - 8, s + n - 8, 8);
    } else if (n >= 4) {
        ZXH_MEMCPY(d, s, 4);
        ZXH_MEMCPY(d + n - 4, s + n - 4, 4);
    } else if (n) {
        d[0] = s[0];
        if (n > 1) ZXH_MEMCPY(d + n - 2, s + n - 2, 2);
    }
#endif
}

/* Copies of zxh_refill(): the library's is faster with AVX-512, zxh_copy() elsewhere. */
#if defined(ZXH_AVX512)
#define ZXH_REFILL_COPY ZXH_MEMCPY
#else
#define ZXH_REFILL_COPY zxh_copy
#endif

/* zxh_update() when the len bytes at p do not fit after the n pending ones. */
ZXH_NOINLINE void zxh_refill(zxh_state_t* st, const uint8_t* p, size_t len, size_t n) {
    const size_t room = ZXH_STRIDE - n;
    uint64_t* const a = ZXH_A(st);
    uint8_t* const buf = (uint8_t*)(void*)(a + ZXH_LANES);
    uint8_t* const next = buf + ZXH_STRIDE;
    size_t strides;
    if (n) { /* completes the pending stride */
        ZXH_REFILL_COPY(next + n, p, room);
        p += room;
        len -= room;
    }
    strides = (size_t)zxh_whole(len - 1); /* straight from the input, at least one if n is 0 */
    if (n)
        zxh_strides(a, next, p, strides + 1);
    else
        zxh_strides(a, p, p + ZXH_STRIDE, strides);
    p += strides * ZXH_STRIDE;
    len -= strides * ZXH_STRIDE;
    ZXH_REFILL_COPY(buf, strides ? p - ZXH_STRIDE : next, ZXH_STRIDE);
    ZXH_REFILL_COPY(next, p, len);
}

/**
 * @brief Adds the next bytes. Pieces of 4 KiB and more run at close to full speed.
 * @param st  State set up by zxh_init().
 * @param ptr Data, not needed after the call; may be NULL when @p len is 0.
 * @param len Size in bytes.
 */
static inline void zxh_update(zxh_state_t* st, const void* ptr, size_t len) {
    const uint8_t* p = (const uint8_t*)ptr;
    const size_t n = zxh_pending(st);
    if (len == 0) return;
#if defined(__GNUC__) && !defined(__clang__)
    /* else GCC warns about paths never taken */
    __asm__("" : "+r"(p));
    if (__builtin_constant_p(len) && len > ZXH_STRIDE && n > ZXH_STRIDE) __builtin_unreachable();
#endif
    st->len += len;
    if (len <= ZXH_STRIDE - n)
        zxh_copy((uint8_t*)(void*)(ZXH_A(st) + ZXH_LANES) + ZXH_STRIDE + n, p, len);
    else
        zxh_refill(st, p, len, n);
}

/** @brief zxh64() of the bytes received so far. More can be added afterwards. */
static inline uint64_t zxh_digest64(const zxh_state_t* st) { return zxh_finish(st, 0).lo; }

/** @brief zxh128() of the bytes received so far. More can be added afterwards. */
static inline zxh128_t zxh_digest128(const zxh_state_t* st) { return zxh_finish(st, 1); }

/** @brief zxh32() of the bytes received so far. More can be added afterwards. */
static inline uint32_t zxh_digest32(const zxh_state_t* st) {
    const uint64_t h = zxh_digest64(st);
    return (uint32_t)(h ^ (h >> 32));
}
/** @} */

/** @brief Name of the backend compiled in, for example "neon". */
static inline const char* zxh_backend(void) {
#if defined(ZXH_AVX512)
    return "avx512";
#elif defined(ZXH_AVX2)
    return "avx2";
#elif defined(ZXH_SSE2)
    return "sse2";
#elif defined(ZXH_SVE2)
    return "sve2";
#elif defined(ZXH_NEON)
    return "neon";
#elif defined(ZXH_WASM)
    return "wasm-simd128";
#elif defined(ZXH_LASX)
    return "lasx";
#elif defined(ZXH_LSX)
    return "lsx";
#elif defined(ZXH_RVV)
    return "rvv";
#else
    return "scalar";
#endif
}

#undef ZXH_STRIDE
#undef ZXH_LANES
#undef ZXH_JOINED
#undef ZXH_SHORT_MAX
#undef ZXH_MID_MAX
#undef ZXH_GOLDEN
#undef ZXH_MEMCPY
#undef ZXH_LOAD
#undef ZXH_LOAD_WORDS
#undef ZXH_STORE
#undef ZXH_SET1
#undef ZXH_ADD
#undef ZXH_XOR
#undef ZXH_32
#undef ZXH_VL
#undef ZXH_M
#undef ZXH_FULL
#undef ZXH_HALF
#undef ZXH_MASK
#undef ZXH_M_WIDE
#undef ZXH_CAST
#undef ZXH_TRUNC
#undef ZXH_MLAL
#undef ZXH_RETYPE
#undef ZXH_LO
#undef ZXH_HI
#undef ZXH_REGS
#undef ZXH_COLS
#undef ZXH_IN
#undef ZXH_GET
#undef ZXH_PUT
#undef ZXH_INIT
#undef ZXH_ORDER
#undef ZXH_JOIN
#undef ZXH_OUT
#undef ZXH_SWAP
#undef ZXH_MULQ
#undef ZXH_FOLD
#undef ZXH_EVEN4
#undef ZXH_ODD4
#undef ZXH_ALL4
#undef ZXH_EVEN2
#undef ZXH_ODD2
#undef ZXH_ROUND2
#undef ZXH_A
#undef ZXH_STATE_PAD
#undef ZXH_REFILL_COPY
#undef ZXH_HIDE
#undef ZXH_NOSCHED
#undef ZXH_PREFETCH
#undef ZXH_FETCH
#undef ZXH_FETCH_AT
#undef ZXH_STEP
#undef ZXH_STEPS
#undef ZXH_MIX
#undef ZXH_SPLIT
#undef ZXH_EVENS
#undef ZXH_ODDS
#undef ZXH_READ
#undef ZXH_W

#endif /* ZXHASH_H */
