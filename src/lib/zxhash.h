/* SPDX-License-Identifier: BSD-3-Clause */
/*
 * zxhash - Fast non-cryptographic checksum
 *
 * Copyright (c) Bertrand Lebonnois.
 */

/**
 * @file zxhash.h
 * @brief Fast 128/64/32-bit integrity checksum. Single header, C99.
 */

/*
 * Tuned for data chunks of 4 KiB and more. Same result on every backend, picked at compile
 * time: AVX-512F, AVX2, SSE2, NEON, RVV, LASX, LSX, wasm SIMD128, scalar (ZXH_SCALAR forces
 * scalar, ZXH_NO_INT128 avoids unsigned __int128).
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
#define ZXH_BLOCK 128                    /* bytes per step of zxh_mid */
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

ZXH_INLINE uint64_t zxh_le64(const uint8_t* p) {
    uint64_t v;
#if defined(ZXH_BIG_ENDIAN)
    int i;
    v = 0;
    for (i = 7; i >= 0; i--) v = (v << 8) | p[i];
#else
    ZXH_MEMCPY(&v, p, sizeof v);
#endif
    return v;
}

ZXH_INLINE uint64_t zxh_le32(const uint8_t* p) {
#if defined(ZXH_BIG_ENDIAN)
    return (uint64_t)p[0] | ((uint64_t)p[1] << 8) | ((uint64_t)p[2] << 16) | ((uint64_t)p[3] << 24);
#else
    uint32_t v;
    ZXH_MEMCPY(&v, p, sizeof v);
    return v;
#endif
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

/* Hides where x comes from, so that the compiler neither vectorizes the scalar mixing nor rebuilds
 * the keys 16 bits at a time: both are slower. */
#if (defined(__x86_64__) || defined(__aarch64__) || defined(__loongarch64)) && defined(__GNUC__)
#define ZXH_HIDE(x) __asm__("" : "+r"(x))
#else
#define ZXH_HIDE(x) ((void)0)
#endif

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
    uint64_t ka = k[2 * i] + seed, kb = k[2 * i + 1] + seed;
    ZXH_HIDE(ka);
    ZXH_HIDE(kb);
    s[2] += zxh_le64(p) + zxh_le64(p + 8);
    zxh_absorb(s, zxh_le64(p) ^ ka, zxh_le64(p + 8) ^ kb);
}

/** @brief 128-bit result. */
typedef struct {
    uint64_t lo; /**< Low half, equal to zxh64() of the same input. */
    uint64_t hi; /**< High half. */
} zxh128_t;

/* From the pair s to the result; k is zxh_k. */
ZXH_INLINE uint64_t zxh_end64(const uint64_t s[2], const uint64_t* k, uint64_t len, uint64_t seed) {
    return zxh_fold((s[0] + len * ZXH_GOLDEN) ^ k[50], s[1] ^ (k[51] + seed));
}
/* s[2], a sum of the words or of the state, keeps a change that a factor of 0 or 1 hides from s[0]
 * and s[1]. */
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

/* Vector layer: zxh_v holds ZXH_W bytes. ZXH_LO / ZXH_HI(a, x, y) add to a the products of the
 * 32-bit words in the low / high 64 bits of each 128-bit piece of x and y. ZXH_CROSS(u, x, y) is
 * u + HI with its two 64-bit lanes swapped, + LO. ZXH_FLIP swaps the halves of each lane. */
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
#define ZXH_SHL(a, n) _mm512_slli_epi64((a), (n))
#define ZXH_SHR32(x) _mm512_srli_epi64((x), 32)
#define ZXH_FLIP(x) _mm512_shuffle_epi32((x), (_MM_PERM_ENUM)0xB1)
/* the even products, and the odd ones swapped: no unpacking */
#define ZXH_CROSS(u, x, y)                                                                 \
    ZXH_ADD(_mm512_mul_epu32((x), (y)),                                                    \
            _mm512_shuffle_epi32(ZXH_ADD(u, _mm512_mul_epu32(_mm512_srli_epi64((x), 32),   \
                                                             _mm512_srli_epi64((y), 32))), \
                                 (_MM_PERM_ENUM)0x4E))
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
#define ZXH_SHL(a, n) _mm256_slli_epi64((a), (n))
#define ZXH_SHR32(x) _mm256_srli_epi64((x), 32)
#define ZXH_FLIP(x) _mm256_shuffle_epi32((x), 0xB1)
/* the even products, and the odd ones swapped: no unpacking */
#define ZXH_CROSS(u, x, y)                                                                 \
    ZXH_ADD(_mm256_mul_epu32((x), (y)),                                                    \
            _mm256_shuffle_epi32(ZXH_ADD(u, _mm256_mul_epu32(_mm256_srli_epi64((x), 32),   \
                                                             _mm256_srli_epi64((y), 32))), \
                                 0x4E))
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
#define ZXH_SHL(a, n) _mm_slli_epi64((a), (n))
#define ZXH_SHR32(x) _mm_srli_epi64((x), 32)
#define ZXH_FLIP(x) _mm_shuffle_epi32((x), 0xB1)
/* the even products, and the odd ones swapped: no unpacking */
#define ZXH_CROSS(u, x, y)       \
    ZXH_ADD(                     \
        _mm_mul_epu32((x), (y)), \
        _mm_shuffle_epi32(       \
            ZXH_ADD(u, _mm_mul_epu32(_mm_srli_epi64((x), 32), _mm_srli_epi64((y), 32))), 0x4E))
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
#define ZXH_SHL(a, n) vshlq_n_u64((a), (n))
#define ZXH_SHR32(x) vshrq_n_u64((x), 32)
#define ZXH_FLIP(x) vreinterpretq_u64_u32(vrev64q_u32(ZXH_32(x)))
#define ZXH_SWAP(x) vextq_u64((x), (x), 1)
#define ZXH_CROSS(u, x, y) ZXH_LO(ZXH_SWAP(ZXH_HI(u, x, y)), x, y)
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
#define ZXH_SHL(a, n) wasm_i64x2_shl((a), (n))
#define ZXH_SHR32(x) wasm_u64x2_shr((x), 32)
#define ZXH_FLIP(x) wasm_i32x4_shuffle((x), (x), 1, 0, 3, 2)
#define ZXH_SWAP(x) wasm_i64x2_shuffle((x), (x), 1, 0)
#define ZXH_CROSS(u, x, y) ZXH_LO(ZXH_SWAP(ZXH_HI(u, x, y)), x, y)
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
#define ZXH_SHL(a, n) __lasx_xvslli_d((a), (n))
#define ZXH_SHR32(x) __lasx_xvsrli_d((x), 32)
#define ZXH_FLIP(x) __lasx_xvshuf4i_w((x), 0xB1)
#define ZXH_CROSS(u, x, y)                  \
    ZXH_ADD(__lasx_xvmulwev_d_wu((x), (y)), \
            __lasx_xvshuf4i_w(ZXH_ADD(u, __lasx_xvmulwod_d_wu((x), (y))), 0x4E))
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
#define ZXH_SHL(a, n) __lsx_vslli_d((a), (n))
#define ZXH_SHR32(x) __lsx_vsrli_d((x), 32)
#define ZXH_FLIP(x) __lsx_vshuf4i_w((x), 0xB1)
#define ZXH_CROSS(u, x, y)                \
    ZXH_ADD(__lsx_vmulwev_d_wu((x), (y)), \
            __lsx_vshuf4i_w(ZXH_ADD(u, __lsx_vmulwod_d_wu((x), (y))), 0x4E))
#elif defined(ZXH_RVV)
/* ZXH_W is the register size promised to the compiler; wider registers are only partly used. */
typedef vuint64m1_t zxh_v;
#if __riscv_v_min_vlen >= 512
#define ZXH_W 64
#elif __riscv_v_min_vlen >= 256
#define ZXH_W 32
#else
#define ZXH_W 16
#endif
#define ZXH_VL (ZXH_W / 8)
/* by bytes: 64-bit loads of unaligned addresses may trap */
#define ZXH_8(x) __riscv_vreinterpret_v_u64m1_u8m1(x)
#define ZXH_64(x) __riscv_vreinterpret_v_u8m1_u64m1(x)
#define ZXH_LOAD(p) ZXH_64(__riscv_vle8_v_u8m1((const uint8_t*)(p), ZXH_W))
#define ZXH_STORE(p, v) __riscv_vse8_v_u8m1((uint8_t*)(p), ZXH_8(v), ZXH_W)
#define ZXH_SET1(x) __riscv_vmv_v_x_u64m1((x), ZXH_VL)
#define ZXH_ADD(a, b) __riscv_vadd_vv_u64m1((a), (b), ZXH_VL)
#define ZXH_XOR(a, b) ZXH_64(__riscv_vxor_vv_u8m1(ZXH_8(a), ZXH_8(b), ZXH_W))
/* ZXH_EVEN / ZXH_ODD pack the low / high 64 bits of each 128-bit piece at the bottom. */
#if ZXH_W == 16
#define ZXH_EVEN(x) (x)
#define ZXH_ODD(x) __riscv_vslidedown_vx_u64m1((x), 1, 1)
#else
/* one bit of the mask per 64-bit lane */
#define ZXH_PICK(x, mask)       \
    __riscv_vcompress_vm_u64m1( \
        (x), __riscv_vreinterpret_v_u8m1_b64(__riscv_vmv_v_x_u8m1((mask), 1)), ZXH_VL)
#define ZXH_EVEN(x) ZXH_PICK(x, 0x55)
#define ZXH_ODD(x) ZXH_PICK(x, 0xAA)
#endif
#define ZXH_32(x) __riscv_vlmul_trunc_v_u32m1_u32mf2(__riscv_vreinterpret_v_u64m1_u32m1(x))
#define ZXH_MLA(a, x, y) __riscv_vwmaccu_vv_u64m1((a), ZXH_32(x), ZXH_32(y), ZXH_VL)
#define ZXH_LO(a, x, y) ZXH_MLA(a, ZXH_EVEN(x), ZXH_EVEN(y))
#define ZXH_HI(a, x, y) ZXH_MLA(a, ZXH_ODD(x), ZXH_ODD(y))
#define ZXH_SHL(a, n) __riscv_vsll_vx_u64m1((a), (n), ZXH_VL)
#define ZXH_SHR32(x) __riscv_vsrl_vx_u64m1((x), 32, ZXH_VL)
#define ZXH_FLIP(x) __riscv_vor_vv_u64m1(ZXH_SHL(x, 32), ZXH_SHR32(x), ZXH_VL)
#define ZXH_SWAP(x)                                                                               \
    __riscv_vrgather_vv_u64m1((x), __riscv_vxor_vx_u64m1(__riscv_vid_v_u64m1(ZXH_VL), 1, ZXH_VL), \
                              ZXH_VL)
#define ZXH_NARROW(x, n) __riscv_vnsrl_wx_u32mf2((x), (n), ZXH_VL)
#define ZXH_MLAN(a, x, y, n) \
    __riscv_vwmaccu_vv_u64m1((a), ZXH_NARROW(x, n), ZXH_NARROW(y, n), ZXH_VL)
#define ZXH_CROSS(u, x, y) ZXH_MLAN(ZXH_SWAP(ZXH_MLAN(u, x, y, 32)), x, y, 0)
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
#  define ZXH_INIT(i) zxh_v v##i = ZXH_ADD(ZXH_LOAD((const uint8_t*)zxh_k + ZXH_W * i), vs);
#  define ZXH_GET(i) zxh_v v##i = ZXH_LOAD((const uint8_t*)a + ZXH_W * i);
#  define ZXH_PUT(i) ZXH_STORE((uint8_t*)a + ZXH_W * i, v##i);
#  define ZXH_IN(i) ZXH_XOR(v##i, ZXH_LOAD(p + ZXH_W * i))
/* The three pairs are independent. Last to first gives fewer spills on Arm and RISC-V. */
#  if defined(__aarch64__) || defined(ZXH_RVV)
#    define ZXH_ORDER(P, Q, R) R Q P
#  else
#    define ZXH_ORDER(P, Q, R) P Q R
#  endif
/* Each product is added to a row of the next pair. With its own row, constant data would drive low
 * halves to zero, where two flipped bits can cancel. */
#  define ZXH_STEP(a, b, c, d, e, f)                                      \
      {                                                                   \
          const zxh_v x0 = ZXH_IN(a), y0 = ZXH_IN(b), x1 = ZXH_IN(c);     \
          const zxh_v y1 = ZXH_IN(d), x2 = ZXH_IN(e), y2 = ZXH_IN(f);     \
          ZXH_ORDER(v##a = ZXH_HI(y1, x0, y0); v##b = ZXH_LO(x1, x0, y0); \
                    , v##c = ZXH_HI(y2, x1, y1); v##d = ZXH_LO(x2, x1, y1); \
                    , v##e = ZXH_HI(y0, x2, y2); v##f = ZXH_LO(x0, x2, y2);) \
      }
#  define ZXH_JOIN(a, b, c, d, e, f)                                      \
      {                                                                   \
          zxh_v x = ZXH_ADD(ZXH_ADD(v##b, v##d), v##f);                   \
          zxh_v y = ZXH_ADD(ZXH_ADD(v##a, v##c), v##e);                   \
          x = ZXH_HI(ZXH_HI(ZXH_HI(x, v##a, v##d), v##c, v##f), v##e, v##b); \
          y = ZXH_LO(ZXH_LO(ZXH_LO(y, v##a, v##d), v##c, v##f), v##e, v##b); \
          ZXH_STORE((uint8_t*)j + ZXH_W * a, x);                          \
          ZXH_STORE((uint8_t*)j + ZXH_W * b, y);                          \
      }
/* clang-format on */
#else
ZXH_INLINE void zxh_step(uint64_t* a, const uint8_t* p) {
    uint64_t x[ZXH_LANES];
    int i, k;
    for (i = 0; i < ZXH_LANES; i++) x[i] = a[i] ^ zxh_le64(p + 8 * i);
    for (i = 0; i < ZXH_LANES; i += 16) { /* pair (X, Y) = x[i..], n = the next pair */
        const uint64_t* const c = x + i;
        const uint64_t* const n = x + (i == 32 ? 0 : i + 16);
        for (k = 0; k < 8; k += 2) {
            a[i + k] = n[8 + k] + (uint64_t)(uint32_t)c[k + 1] * (uint32_t)c[k + 9];
            a[i + k + 1] = n[9 + k] + (c[k + 1] >> 32) * (c[k + 9] >> 32);
            a[i + k + 8] = n[k] + (uint64_t)(uint32_t)c[k] * (uint32_t)c[k + 8];
            a[i + k + 9] = n[k + 1] + (c[k] >> 32) * (c[k + 8] >> 32);
        }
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
#define ZXH_PREFETCH 1024 * 3
#elif defined(ZXH_LASX) || defined(ZXH_LSX)
#define ZXH_PREFETCH 1024
#else
#define ZXH_PREFETCH 0
#endif
#endif
#if ZXH_PREFETCH > 0 && defined(ZXH_W) && defined(__AVX512F__)
#define ZXH_FETCH(q) _mm_prefetch((const char*)(q), _MM_HINT_T0)
#elif ZXH_PREFETCH > 0 && defined(ZXH_W) && defined(__GNUC__)
#define ZXH_FETCH(q) __builtin_prefetch((const void*)(q))
#endif
#if defined(ZXH_FETCH)
ZXH_INLINE void zxh_prefetch(const uint8_t* p) {
    const uintptr_t q = (uintptr_t)p + ZXH_PREFETCH;
    int i;
    for (i = 0; i < ZXH_STRIDE; i += 64) ZXH_FETCH(q + (uintptr_t)i);
}
#else
#define zxh_prefetch(p) ((void)0)
#endif

/* ZXH_SHORT_MAX < len <= ZXH_MID_MAX: a state of 64 bytes, cheap to set up and to reduce.
 * Each word is also added whole, never where its own product goes: no factor can hide it. Between
 * two blocks, a ^ (a << 7) keeps opposite changes from canceling; not a * 129, which clang computes
 * outside the vector registers. The high bits can still cancel: for zxh128, c doubles at each block
 * and adds the high halves of the state. */
#if defined(ZXH_W)
/* clang-format off */
#  if ZXH_W == 64
#    define ZXH_ROW(F) F(0)
#  elif ZXH_W == 32
#    define ZXH_ROW(F) F(0) F(1)
#  else
#    define ZXH_ROW(F) F(0) F(1) F(2) F(3)
#  endif
/* clang-format on */
/* Keeps the state out of the sum of the products: a shorter chain from block to block. */
#if (defined(__x86_64__) && defined(__GNUC__)) || (defined(__aarch64__) && defined(__clang__))
#if defined(__aarch64__)
#define ZXH_HIDE_V(x) __asm__("" : "+w"(x))
#else
#define ZXH_HIDE_V(x) __asm__("" : "+x"(x))
#endif
#else
#define ZXH_HIDE_V(x) ((void)0)
#endif
#define ZXH_AT(q, i) ZXH_LOAD((const uint8_t*)(q) + ZXH_W * i)
#define ZXH_MID_INIT(i) zxh_v v##i = ZXH_AT(zxh_k + 36, i), c##i = ZXH_SET1(0);
#define ZXH_MID_STEP(i)                                                \
    {                                                                  \
        const zxh_v u = ZXH_AT(p, i), w = ZXH_AT(p + 64, i);           \
        const zxh_v x = ZXH_XOR(u, ZXH_AT(k, i));                      \
        const zxh_v y = ZXH_ADD(ZXH_XOR(w, ZXH_AT(k + 8, i)), vs);     \
        zxh_v m = ZXH_ADD(ZXH_FLIP(w), ZXH_CROSS(u, x, y));            \
        ZXH_HIDE_V(m);                                                 \
        v##i = ZXH_ADD(ZXH_XOR(v##i, ZXH_SHL(v##i, 7)), m);            \
        if (sum) c##i = ZXH_ADD(ZXH_ADD(c##i, c##i), ZXH_SHR32(v##i)); \
    }
#define ZXH_MID_PUT(i)                        \
    ZXH_STORE((uint8_t*)j + ZXH_W * i, v##i); \
    if (sum) ZXH_STORE((uint8_t*)c + ZXH_W * i, ZXH_ADD(c##i, v##i));
#else
ZXH_INLINE void zxh_mid_step(uint64_t a[8], uint64_t c[8], const uint8_t* p, const uint64_t* k,
                             uint64_t seed) {
    int i;
    for (i = 0; i < 8; i += 2) {
        const uint64_t u0 = zxh_le64(p + 8 * i), u1 = zxh_le64(p + 8 * i + 8);
        const uint64_t w0 = zxh_le64(p + 8 * i + 64), w1 = zxh_le64(p + 8 * i + 72);
        const uint64_t x0 = u0 ^ k[i], y0 = (w0 ^ k[i + 8]) + seed;
        const uint64_t x1 = u1 ^ k[i + 1], y1 = (w1 ^ k[i + 9]) + seed;
        a[i] = (a[i] ^ (a[i] << 7)) + u1 + ((w0 << 32) | (w0 >> 32)) +
               (uint64_t)(uint32_t)x0 * (uint32_t)y0 + (x1 >> 32) * (y1 >> 32);
        a[i + 1] = (a[i + 1] ^ (a[i + 1] << 7)) + u0 + ((w1 << 32) | (w1 >> 32)) +
                   (uint64_t)(uint32_t)x1 * (uint32_t)y1 + (x0 >> 32) * (y0 >> 32);
    }
    for (i = 0; i < 8; i++) c[i] = 2 * c[i] + (a[i] >> 32);
}
#endif
/* sum: also set s[2], for zxh128. */
ZXH_INLINE void zxh_mid(uint64_t s[3], const uint8_t* p, size_t len, uint64_t seed, int sum) {
    const uint8_t* const last = p + len - ZXH_BLOCK;
    const uint64_t* k = zxh_k; /* one word further for each block */
    uint64_t j[8], c[8];
    int i;
#if defined(ZXH_W)
    const zxh_v vs = ZXH_SET1(seed);
    ZXH_ROW(ZXH_MID_INIT)
    do {
        ZXH_ROW(ZXH_MID_STEP)
        p += ZXH_BLOCK;
        k++;
    } while (p < last);
    p = last;
    k = zxh_k + 35;
    ZXH_ROW(ZXH_MID_STEP)
    ZXH_ROW(ZXH_MID_PUT)
#else
    for (i = 0; i < 8; i++) j[i] = zxh_k[36 + i], c[i] = 0;
    do {
        zxh_mid_step(j, c, p, k, seed);
        p += ZXH_BLOCK;
        k++;
    } while (p < last);
    zxh_mid_step(j, c, last, zxh_k + 35, seed);
    for (i = 0; i < 8; i++) c[i] += j[i];
#endif
    k = zxh_k + 16;
    ZXH_HIDE(k);
    if (sum)
        for (i = 0; i < 8; i++) s[2] += c[i];
    for (i = 0; i < 8; i += 2) zxh_absorb(s, j[i] ^ k[i + 1], j[i + 1] ^ k[i]);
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
            zxh_prefetch(p);
            ZXH_COLS(ZXH_STEP)
            p += ZXH_STRIDE;
        } while (p < last);
        p = last;
        ZXH_COLS(ZXH_STEP)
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
    uint64_t s[3] = {0, 0, 0};
    zxh_mid(s, p, len, seed, 0);
    ZXH_HIDE(k);
    return zxh_end64(s, k, len, seed);
}
ZXH_NOINLINE zxh128_t zxh_mid128(const uint8_t* p, size_t len, uint64_t seed) {
    const uint64_t* k = zxh_k;
    uint64_t s[3] = {0, 0, 0};
    zxh_mid(s, p, len, seed, 1);
    ZXH_HIDE(k);
    return zxh_end128(s, k, len, seed);
}

/* Out of line for the same reason. gcc's first scheduling pass causes spills: without it, 44 to
 * 54 GB/s on Neoverse V2, 2.2 to 3.1 on SpacemiT X60. */
#if (defined(__aarch64__) || defined(ZXH_RVV)) && defined(__GNUC__) && !defined(__clang__)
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
 * @brief 64-bit checksum.
 * @param p    Data; may be NULL when @p len is 0. No alignment is required.
 * @param len  Size in bytes.
 * @param seed Any value; another seed gives an unrelated result.
 * @return The checksum, the same on every platform and backend.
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
 * @brief 128-bit checksum, for fewer accidental collisions. No harder to attack than zxh64().
 * @param p    Data; may be NULL when @p len is 0.
 * @param len  Size in bytes.
 * @param seed Any value.
 * @return Both halves of the checksum; the low one is zxh64().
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
 * @brief 32-bit checksum: the two halves of zxh64() XORed.
 * @param p    Data; may be NULL when @p len is 0.
 * @param len  Size in bytes.
 * @param seed Any value.
 * @return The checksum.
 */
static inline uint32_t zxh32(const void* p, size_t len, uint64_t seed) {
    const uint64_t h = zxh64(p, len, seed);
    return (uint32_t)(h ^ (h >> 32));
}

/**
 * @defgroup streaming Streaming
 * @brief The same checksums for data that arrives in pieces.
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

/* Absorbs n > 0 strides. */
ZXH_NOSCHED ZXH_NOINLINE void zxh_strides(uint64_t* a, const uint8_t* p, size_t n) {
#if defined(ZXH_W)
    ZXH_REGS(ZXH_GET)
    do {
        zxh_prefetch(p);
        ZXH_COLS(ZXH_STEP)
        p += ZXH_STRIDE;
    } while (--n);
    ZXH_REGS(ZXH_PUT)
#else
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
        zxh_mid(s, st->buf + ZXH_STRIDE + n - len, len, st->seed, sum);
    } else {
        const uint8_t* const p = st->buf + n; /* the last ZXH_STRIDE bytes received */
        uint64_t j[ZXH_JOINED];
#if defined(ZXH_W)
        const uint64_t* const a = st->a;
        ZXH_REGS(ZXH_GET)
        ZXH_COLS(ZXH_STEP)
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
 * @brief Starts a checksum, or starts over with a state already used.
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
        zxh_strides(st->a, next, 1);
        ZXH_MEMCPY(st->buf, next, ZXH_STRIDE);
    }
    if (len > ZXH_STRIDE) { /* straight from the input */
        const size_t strides = (len - 1) / ZXH_STRIDE;
        zxh_strides(st->a, p, strides);
        p += strides * ZXH_STRIDE;
        len -= strides * ZXH_STRIDE;
        ZXH_MEMCPY(st->buf, p - ZXH_STRIDE, ZXH_STRIDE);
    }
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
#undef ZXH_BLOCK
#undef ZXH_ROW
#undef ZXH_AT
#undef ZXH_HIDE_V
#undef ZXH_MID_INIT
#undef ZXH_MID_STEP
#undef ZXH_MID_PUT
#undef ZXH_GOLDEN
#undef ZXH_MEMCPY
#undef ZXH_LOAD
#undef ZXH_STORE
#undef ZXH_SET1
#undef ZXH_ADD
#undef ZXH_XOR
#undef ZXH_32
#undef ZXH_8
#undef ZXH_64
#undef ZXH_VL
#undef ZXH_EVEN
#undef ZXH_ODD
#undef ZXH_PICK
#undef ZXH_MLA
#undef ZXH_MLAN
#undef ZXH_NARROW
#undef ZXH_SHR32
#undef ZXH_SHL
#undef ZXH_FLIP
#undef ZXH_SWAP
#undef ZXH_CROSS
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
#undef ZXH_W

#endif /* ZXHASH_H */
