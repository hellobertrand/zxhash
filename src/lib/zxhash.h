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

/* p from zxh_align() or zxh_pair() */
ZXH_INLINE uint64_t zxh_word(const uint8_t* p) {
    uint64_t v;
#if defined(ZXH_BIG_ENDIAN)
    int i;
    v = 0;
    for (i = 7; i >= 0; i--) v = (v << 8) | p[i];
#elif defined(ZXH_STRICT_ALIGN)
    ZXH_MEMCPY(&v, __builtin_assume_aligned(p, 8), sizeof v);
#else
    ZXH_MEMCPY(&v, p, sizeof v);
#endif
    return v;
}

#if defined(ZXH_STRICT_ALIGN)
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
#endif

ZXH_INLINE uint64_t zxh_le64(const uint8_t* p) {
#if defined(ZXH_STRICT_ALIGN)
    if ((uintptr_t)p % 8) return zxh_bytes(p);
#endif
    return zxh_word(p);
}

/* p, or w with its 16 bytes if reads must be aligned */
ZXH_INLINE const uint8_t* zxh_pair(const uint8_t* p, uint64_t w[2]) {
#if defined(ZXH_STRICT_ALIGN)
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
#else
    (void)w;
    return p;
#endif
}

/* p, or its n bytes copied to t if it is not aligned */
ZXH_INLINE const uint8_t* zxh_align(const uint8_t* p, size_t n, uint64_t* t) {
#if defined(ZXH_STRICT_ALIGN)
    if ((uintptr_t)p % 8) {
        ZXH_MEMCPY(t, p, n);
        return (const uint8_t*)t;
    }
#endif
    (void)n;
    (void)t;
    return p;
}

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

/* Known limit of zxh64 and zxh32, up to ZXH_MID_MAX bytes: a factor of 0 or 1 can hide a change of
 * the other one. About 1 chance in 2^64 by accident, but easy on purpose. */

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

/* len <= ZXH_SHORT_MAX */
ZXH_INLINE void zxh_short(uint64_t s[3], const uint64_t* k, const uint8_t* p, size_t len,
                          uint64_t seed) {
    if (len <= 16) {
        uint64_t a = 0, b = 0;
        if (len >= 8) {
            a = zxh_le64(p);
            b = zxh_le64(p + len - 8);
        } else if (len >= 4) {
            a = zxh_le32(p);
            b = zxh_le32(p + len - 4);
        } else if (len > 0) {
            a = (uint64_t)p[0] | ((uint64_t)p[len >> 1] << 8) | ((uint64_t)p[len - 1] << 16);
        }
        s[2] = a + b;
        zxh_absorb(s, a ^ (k[0] + seed), b ^ (k[1] + seed));
    } else {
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
}

/* ZXH_SHORT_MAX < len <= ZXH_MID_MAX. Four chains hide the latency of the multiplier. */
#define ZXH_CHAIN(i)                                        \
    {                                                       \
        const uint64_t a = zxh_word(p + 16 * i) ^ x##i;     \
        const uint64_t b = zxh_word(p + 16 * i + 8) ^ y##i; \
        zxh_mul(a, b, &x##i, &y##i);                        \
        ZXH_HIDE(x##i);                                     \
        ZXH_HIDE(y##i);                                     \
    }
#define ZXH_CHAIN_FIRST(i)                                       \
    uint64_t x##i = k[2 * i] + seed, y##i = k[2 * i + 1] + seed; \
    {                                                            \
        const uint64_t a = zxh_word(p + 16 * i) ^ x##i;          \
        const uint64_t b = zxh_word(p + 16 * i + 8) ^ y##i;      \
        zxh_mul(a, b, &x##i, &y##i);                             \
        x##i ^= a;                                               \
        y##i += b;                                               \
        ZXH_HIDE(x##i);                                          \
        ZXH_HIDE(y##i);                                          \
    }
ZXH_INLINE void zxh_mid(uint64_t s[2], const uint64_t* k, const uint8_t* p, size_t len,
                        uint64_t seed) {
    const uint8_t* const last = p + len - 64;
    uint64_t t[8];
    ZXH_CHAIN_FIRST(0)
    ZXH_CHAIN_FIRST(1)
    ZXH_CHAIN_FIRST(2)
    ZXH_CHAIN_FIRST(3)
    p += 64;
    do {
        ZXH_CHAIN(0)
        ZXH_CHAIN(1)
        ZXH_CHAIN(2)
        ZXH_CHAIN(3)
        p += 64;
        ZXH_HIDE(p);
    } while (p < last);
    p = zxh_align(last, sizeof t, t);
    ZXH_CHAIN(0)
    ZXH_CHAIN(1)
    ZXH_CHAIN(2)
    ZXH_CHAIN(3)
    zxh_absorb(s, x0 ^ k[8], y0 ^ k[9]);
    zxh_absorb(s, x1 ^ k[10], y1 ^ k[11]);
    zxh_absorb(s, x2 ^ k[12], y2 ^ k[13]);
    zxh_absorb(s, x3 ^ k[14], y3 ^ k[15]);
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
/* ZXH_W is the register size promised to the compiler, in pairs for 256 bits; wider registers are
 * only partly used. */
#if __riscv_v_min_vlen >= 256 && __riscv_v_min_vlen < 512
typedef vuint64m2_t zxh_v;
#define ZXH_W 64
#define ZXH_M "m2"
#define ZXH_M_HALF "m1"
#define ZXH_LOAD(p) \
    __riscv_vreinterpret_v_u8m2_u64m2(__riscv_vle8_v_u8m2((const uint8_t*)(p), ZXH_W))
#define ZXH_LOAD_WORDS(p) __riscv_vle64_v_u64m2((p), ZXH_VL)
#define ZXH_STORE(p, v) __riscv_vse64_v_u64m2((uint64_t*)(void*)(p), (v), ZXH_VL)
#define ZXH_SET1(x) __riscv_vmv_v_x_u64m2((x), ZXH_VL)
#define ZXH_ADD(a, b) __riscv_vadd_vv_u64m2((a), (b), ZXH_VL)
#define ZXH_32(x) __riscv_vreinterpret_v_u64m2_u32m2(x)
typedef vuint64m4_t zxh_wide;
#define ZXH_MUL(x, y) __riscv_vwmulu_vv_u64m4(ZXH_32(x), ZXH_32(y), 2 * ZXH_VL)
#define ZXH_MLA(a, x, y) __riscv_vwmaccu_vv_u64m4((a), ZXH_32(x), ZXH_32(y), 2 * ZXH_VL)
/* the lanes of the mask, packed */
#define ZXH_PICK(x, mask)              \
    __riscv_vlmul_trunc_v_u64m4_u64m2( \
        __riscv_vcompress_vm_u64m4((x), __riscv_vlm_v_b16((mask), 2 * ZXH_VL), 2 * ZXH_VL))
#else
typedef vuint64m1_t zxh_v;
#define ZXH_M "m1"
#define ZXH_M_HALF "mf2"
#define ZXH_LOAD(p) \
    __riscv_vreinterpret_v_u8m1_u64m1(__riscv_vle8_v_u8m1((const uint8_t*)(p), ZXH_W))
#define ZXH_LOAD_WORDS(p) __riscv_vle64_v_u64m1((p), ZXH_VL)
#define ZXH_STORE(p, v) __riscv_vse64_v_u64m1((uint64_t*)(void*)(p), (v), ZXH_VL)
#define ZXH_SET1(x) __riscv_vmv_v_x_u64m1((x), ZXH_VL)
#define ZXH_ADD(a, b) __riscv_vadd_vv_u64m1((a), (b), ZXH_VL)
#define ZXH_32(x) __riscv_vreinterpret_v_u64m1_u32m1(x)
typedef vuint64m2_t zxh_wide;
#define ZXH_MUL(x, y) __riscv_vwmulu_vv_u64m2(ZXH_32(x), ZXH_32(y), 2 * ZXH_VL)
#define ZXH_MLA(a, x, y) __riscv_vwmaccu_vv_u64m2((a), ZXH_32(x), ZXH_32(y), 2 * ZXH_VL)
#if __riscv_v_min_vlen >= 512
#define ZXH_W 64
#define ZXH_PICK(x, mask)              \
    __riscv_vlmul_trunc_v_u64m2_u64m1( \
        __riscv_vcompress_vm_u64m2((x), __riscv_vlm_v_b32((mask), 2 * ZXH_VL), 2 * ZXH_VL))
#else
#define ZXH_W 16
#define ZXH_PICK(x, mask)              \
    __riscv_vlmul_trunc_v_u64m2_u64m1( \
        (mask)[0] == 0x33 ? (x) : __riscv_vslidedown_vx_u64m2((x), 2, 2 * ZXH_VL))
#endif
#endif
#define ZXH_VL (ZXH_W / 8)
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
/* The whole stride is read first, in the order of the addresses, each line with its prefetch: on
 * 3C5000L, 7.3 to 9.5 GB/s from memory. */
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
/* In assembly: gcc copies every register of the state. The one copy left is a vadd, on SpacemiT X60
 * twice as fast as vmv. */
#    define ZXH_STR_(x) #x
#    define ZXH_STR(x) ZXH_STR_(x)
#    define ZXH_READ(v, row) \
        "addi %[q], %[p], 64 * " #row "\n vle8.v %[" #v "], (%[q])\n"
#    define ZXH_EOR(v, x, y) "vxor.vv %[" #v "], %[" #x "], %[" #y "]\n"
#    define ZXH_LOW(v, x) "vnsrl.wi %[" #v "], %[" #x "], 0\n"
#    define ZXH_HIGH(v, x) "vnsrl.wx %[" #v "], %[" #x "], %[half]\n"
#    define ZXH_MAC(v, x, y) "vwmaccu.vv %[" #v "], %[" #x "], %[" #y "]\n"
#    define ZXH_STEP(a, b, c, d, e, f)                                                            \
        {                                                                                         \
            typedef struct {                                                                      \
                uint8_t x[ZXH_STRIDE];                                                            \
            } bytes;                                                                              \
            zxh_v t0, t1, t2, t3, t4, t5, t6;                                                     \
            const uint8_t* q;                                                                     \
            __asm__(                                                                              \
                "li %[q], " ZXH_STR(ZXH_W) "\n vsetvli zero, %[q], e8, " ZXH_M ", ta, ma\n"       \
                "vle8.v %[T], (%[p])\n" ZXH_READ(P, 3) ZXH_READ(Q, 4) ZXH_EOR(T, T, A)            \
                ZXH_EOR(A, P, D) ZXH_READ(P, 1) ZXH_EOR(D, Q, E) ZXH_READ(Q, 2) ZXH_EOR(E, P, B)  \
                ZXH_READ(P, 5) ZXH_EOR(B, Q, C) ZXH_EOR(C, P, F) "vadd.vi %[F], %[T], 0\n"        \
                "vsetivli zero, " ZXH_STR(ZXH_W) " / 8, e32, " ZXH_M_HALF ", ta, ma\n"            \
                ZXH_LOW(Q, D) ZXH_LOW(R, C) ZXH_LOW(T, F) ZXH_HIGH(P, F) ZXH_MAC(F, Q, R)         \
                ZXH_HIGH(Q, D) ZXH_HIGH(R, C) ZXH_LOW(S, E) ZXH_HIGH(U, E) ZXH_MAC(E, Q, R)       \
                ZXH_LOW(Q, B) ZXH_LOW(R, A) ZXH_HIGH(V, B) ZXH_MAC(D, Q, R) ZXH_HIGH(R, A)        \
                ZXH_MAC(B, T, S) ZXH_MAC(A, P, U) ZXH_MAC(C, V, R)                                \
                : [A] "+vr"(v##a), [B] "+vr"(v##b), [C] "+vr"(v##c), [D] "+vr"(v##d),             \
                  [E] "+vr"(v##e), [F] "+vr"(v##f), [P] "=&vr"(t0), [Q] "=&vr"(t1),               \
                  [R] "=&vr"(t2), [S] "=&vr"(t3), [T] "=&vr"(t4), [U] "=&vr"(t5),                 \
                  [V] "=&vr"(t6), [q] "=&r"(q)                                                    \
                : [p] "r"(p + ZXH_W * a), [half] "r"(32), "m"(*(const bytes*)p)                   \
                : "vl", "vtype");                                                                 \
        }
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
/* Low and high halves together, split at the end. */
#    define ZXH_JOIN(a, b, c, d, e, f)                                           \
      {                                                                          \
          const zxh_v x = ZXH_ADD(ZXH_ADD(v##b, v##d), v##f);                    \
          const zxh_v y = ZXH_ADD(ZXH_ADD(v##a, v##c), v##e);                    \
          const uint8_t lo[2] = {0x33, 0x33}, hi[2] = {0xCC, 0xCC};              \
          const zxh_wide t = ZXH_MLA(ZXH_MLA(ZXH_MUL(v##a, v##d), v##c, v##f), v##e, v##b); \
          ZXH_STORE(j + ZXH_VL * a, ZXH_ADD(x, ZXH_PICK(t, hi)));                \
          ZXH_STORE(j + ZXH_VL * b, ZXH_ADD(y, ZXH_PICK(t, lo)));                \
      }
#  else
#  define ZXH_JOIN(a, b, c, d, e, f)                                      \
      {                                                                   \
          zxh_v x = ZXH_ADD(ZXH_ADD(v##b, v##d), v##f);                   \
          zxh_v y = ZXH_ADD(ZXH_ADD(v##a, v##c), v##e);                   \
          x = ZXH_HI(ZXH_HI(ZXH_HI(x, v##a, v##d), v##c, v##f), v##e, v##b); \
          y = ZXH_LO(ZXH_LO(ZXH_LO(y, v##a, v##d), v##c, v##f), v##e, v##b); \
          ZXH_STORE((uint8_t*)j + ZXH_W * a, x);                          \
          ZXH_STORE((uint8_t*)j + ZXH_W * b, y);                          \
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
            j[k] += (uint64_t)(uint32_t)x[k + 1] * (uint32_t)y[k + 1];
            j[k + 1] += (x[k + 1] >> 32) * (y[k + 1] >> 32);
            j[8 + k] += (uint64_t)(uint32_t)x[k] * (uint32_t)y[k];
            j[9 + k] += (x[k] >> 32) * (y[k] >> 32);
        }
    }
}
#endif

/* Software prefetch distance in bytes, 0 for none. Speed only: it never faults. */
#if !defined(ZXH_PREFETCH)
#if defined(__AVX512F__)
#define ZXH_PREFETCH (64 * 48)
#elif defined(ZXH_LASX) || defined(ZXH_LSX)
#define ZXH_PREFETCH (64 * 5)
#elif defined(ZXH_AVX2)
#define ZXH_PREFETCH (64 * 8)
#elif defined(ZXH_SVE2)
#define ZXH_PREFETCH (64 * 96)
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

/* From the joined lanes to the pair s. */
ZXH_INLINE void zxh_reduce(uint64_t s[2], const uint64_t j[ZXH_JOINED]) {
    const uint64_t* k = zxh_k;
    int i;
    ZXH_HIDE(k);
    for (i = 0; i < ZXH_JOINED; i += 2) zxh_absorb(s, j[i] ^ k[i + 1], j[i + 1] ^ k[i]);
}

/* len > ZXH_MID_MAX. */
ZXH_INLINE void zxh_long(uint64_t s[2], const uint8_t* p, size_t len, uint64_t seed) {
    const uint8_t* const last = p + len - ZXH_STRIDE;
    uint64_t j[ZXH_JOINED];
#if defined(ZXH_W)
    {
        const zxh_v vs = ZXH_SET1(seed);
        ZXH_REGS(ZXH_INIT)
        do {
            zxh_prefetch(p, last);
            ZXH_STEPS
            p += ZXH_STRIDE;
        } while (p < last);
        p = last;
        ZXH_STEPS
        ZXH_COLS(ZXH_JOIN)
    }
#else
    uint64_t a[ZXH_LANES];
    int i;
    for (i = 0; i < ZXH_LANES; i++) a[i] = zxh_k[i] + seed;
    do {
        zxh_step(a, p);
        p += ZXH_STRIDE;
    } while (p < last);
    zxh_step(a, last);
    zxh_join(j, a);
#endif
    zxh_reduce(s, j);
}

/* Out of line, so that short calls do not save registers for the loops. */
ZXH_NOINLINE uint64_t zxh_mid64(const uint8_t* p, size_t len, uint64_t seed) {
    const uint64_t* k = zxh_k;
    uint64_t s[3] = {0, 0, 0}, t[ZXH_MID_MAX / 8];
    ZXH_HIDE(k);
    p = zxh_align(p, len, t);
    zxh_mid(s, k, p, len, seed);
    return zxh_end64(s, k, len, seed);
}
ZXH_NOINLINE zxh128_t zxh_mid128(const uint8_t* p, size_t len, uint64_t seed) {
    const uint64_t* k = zxh_k;
    uint64_t s[3] = {0, 0, 0}, t[ZXH_MID_MAX / 8];
    ZXH_HIDE(k);
    p = zxh_align(p, len, t);
    s[2] = zxh_sum(p, len);
    zxh_mid(s, k, p, len, seed);
    return zxh_end128(s, k, len, seed);
}

/* Out of line for the same reason. gcc's first scheduling pass causes spills: without it, 44 to
 * 54 GB/s on Neoverse V2. */
#if defined(__aarch64__) && defined(__GNUC__) && !defined(__clang__)
#define ZXH_NOSCHED __attribute__((optimize("no-schedule-insns")))
#else
#define ZXH_NOSCHED
#endif
ZXH_NOSCHED ZXH_NOINLINE uint64_t zxh_long64(const uint8_t* p, size_t len, uint64_t seed) {
    const uint64_t* k = zxh_k;
    uint64_t s[3] = {0, 0, 0};
    zxh_long(s, p, len, seed);
    ZXH_HIDE(k);
    return zxh_end64(s, k, len, seed);
}
ZXH_NOSCHED ZXH_NOINLINE zxh128_t zxh_long128(const uint8_t* p, size_t len, uint64_t seed) {
    const uint64_t* k = zxh_k;
    uint64_t s[3] = {0, 0, 0};
    zxh_long(s, p, len, seed);
    ZXH_HIDE(k);
    return zxh_end128(s, k, len, seed);
}

/**
 * @brief 64-bit hash.
 * @param p    Data; may be NULL when @p len is 0. No alignment is required.
 * @param len  Size in bytes.
 * @param seed Any value; another seed gives an unrelated result.
 * @return The hash, the same on every platform and backend.
 */
static inline uint64_t zxh64(const void* p, size_t len, uint64_t seed) {
    const uint64_t* k = zxh_k;
    uint64_t s[3] = {0, 0, 0};
    if (len <= ZXH_SHORT_MAX) { /* first: short keys then fall through */
        ZXH_HIDE(k);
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
    const uint64_t* k = zxh_k;
    uint64_t s[3] = {0, 0, 0};
    if (len <= ZXH_SHORT_MAX) { /* first: short keys then fall through */
        ZXH_HIDE(k);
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
/** @brief Streaming state, about 1.2 KB. No allocation; may be copied. The fields are private. */
typedef struct {
    uint64_t a[ZXH_LANES];       /**< Lanes, every stride but the pending one absorbed. */
    uint8_t buf[2 * ZXH_STRIDE]; /**< The last stride absorbed, then the pending bytes. */
    uint64_t len;                /**< Bytes received. */
    uint64_t seed;               /**< Seed given to zxh_init(). */
} zxh_state_t;

/* Pending bytes. A full stride waits for the next byte: the last one is absorbed differently. */
ZXH_INLINE size_t zxh_pending(const zxh_state_t* st) {
    return st->len ? (size_t)((st->len - 1) % ZXH_STRIDE) + 1 : 0;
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

/* The pair s for everything received so far, and s[2] if sum is set: only zxh128 needs it. */
ZXH_NOINLINE void zxh_finish(uint64_t s[3], const zxh_state_t* st, int sum) {
    const size_t n = zxh_pending(st);
    if (st->len <= ZXH_SHORT_MAX) {
        zxh_short(s, zxh_k, st->buf + ZXH_STRIDE, n, st->seed);
    } else if (st->len <= ZXH_MID_MAX) { /* buf still holds everything, the pending bytes last */
        const size_t len = (size_t)st->len;
        const uint8_t* const p = st->buf + ZXH_STRIDE + n - len;
        if (sum) s[2] = zxh_sum(p, len);
        zxh_mid(s, zxh_k, p, len, st->seed);
    } else {
        const uint8_t* const p = st->buf + n; /* the last ZXH_STRIDE bytes received */
        uint64_t j[ZXH_JOINED];
#if defined(ZXH_W)
        const uint64_t* const a = st->a;
        ZXH_REGS(ZXH_GET)
        ZXH_STEPS
        ZXH_COLS(ZXH_JOIN)
#else
        uint64_t a[ZXH_LANES];
        ZXH_MEMCPY(a, st->a, sizeof a);
        zxh_step(a, p);
        zxh_join(j, a);
#endif
        zxh_reduce(s, j);
    }
}

/**
 * @brief Starts a hash, or starts over with a state already used.
 * @param st   State to set up; its previous contents do not matter.
 * @param seed Same meaning as for zxh64().
 */
static inline void zxh_init(zxh_state_t* st, uint64_t seed) {
    int i;
    for (i = 0; i < ZXH_LANES; i++) st->a[i] = zxh_k[i] + seed;
    st->len = 0;
    st->seed = seed;
}

/**
 * @brief Adds the next bytes. Pieces of 4 KiB and more run at close to full speed.
 * @param st  State set up by zxh_init().
 * @param ptr Data, not needed after the call; may be NULL when @p len is 0.
 * @param len Size in bytes.
 */
static inline void zxh_update(zxh_state_t* st, const void* ptr, size_t len) {
    const uint8_t* p = (const uint8_t*)ptr;
    const size_t n = zxh_pending(st), room = ZXH_STRIDE - n;
    uint8_t* const next = st->buf + ZXH_STRIDE;
    size_t strides;
    if (len == 0) return;
    st->len += len;
    if (len <= room) {
        ZXH_MEMCPY(next + n, p, len);
        return;
    }
    if (n) { /* completes the pending stride */
        ZXH_MEMCPY(next + n, p, room);
        p += room;
        len -= room;
    }
    strides = (len - 1) / ZXH_STRIDE; /* straight from the input, at least one if n is 0 */
    if (n)
        zxh_strides(st->a, next, p, strides + 1);
    else
        zxh_strides(st->a, p, p + ZXH_STRIDE, strides);
    p += strides * ZXH_STRIDE;
    len -= strides * ZXH_STRIDE;
    ZXH_MEMCPY(st->buf, strides ? p - ZXH_STRIDE : next, ZXH_STRIDE);
    ZXH_MEMCPY(next, p, len);
}

/** @brief zxh64() of the bytes received so far. More can be added afterwards. */
static inline uint64_t zxh_digest64(const zxh_state_t* st) {
    uint64_t s[3] = {0, 0, 0};
    zxh_finish(s, st, 0);
    return zxh_end64(s, zxh_k, st->len, st->seed);
}

/** @brief zxh128() of the bytes received so far. More can be added afterwards. */
static inline zxh128_t zxh_digest128(const zxh_state_t* st) {
    uint64_t s[3] = {0, 0, 0};
    zxh_finish(s, st, 1);
    return zxh_end128(s, zxh_k, st->len, st->seed);
}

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
#undef ZXH_CHAIN
#undef ZXH_CHAIN_FIRST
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
#undef ZXH_M_HALF
#undef ZXH_MUL
#undef ZXH_PICK
#undef ZXH_MLA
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
#undef ZXH_HIDE
#undef ZXH_NOSCHED
#undef ZXH_FETCH
#undef ZXH_STEP
#undef ZXH_STEPS
#undef ZXH_MIX
#undef ZXH_SPLIT
#undef ZXH_EVENS
#undef ZXH_ODDS
#undef ZXH_READ
#undef ZXH_EOR
#undef ZXH_LOW
#undef ZXH_HIGH
#undef ZXH_MAC
#undef ZXH_STR
#undef ZXH_STR_
#undef ZXH_W

#endif /* ZXHASH_H */
