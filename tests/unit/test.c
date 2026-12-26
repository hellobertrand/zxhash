// SPDX-License-Identifier: BSD-3-Clause
/*
 * zxhash - Fast non-cryptographic checksum
 *
 * Copyright (c) Bertrand Lebonnois.
 */

/* Backend against an independent reference, known answers, corruption patterns.
 *   zxhash_test              every case
 *   zxhash_test <case>...    the cases named
 * Exit code 77: this CPU lacks the instructions of the backend compiled in. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "zxhash.h"

#if defined(_WIN32) && (defined(ZXH_AVX2) || defined(ZXH_AVX512))
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

static void* xmalloc(size_t n) {
    void* p = calloc(n, 1);
    if (!p) {
        printf("out of memory\n");
        exit(1);
    }
    return p;
}

static uint64_t rs = 88172645463325252ULL;
static uint64_t rnd(void) {
    rs ^= rs << 13;
    rs ^= rs >> 7;
    rs ^= rs << 17;
    return rs * 0x9E3779B97F4A7C15ULL;
}
static void fill(uint8_t* p, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) p[i] = (uint8_t)(rnd() >> 56);
}
static long checks, fails;
static void check(int ok, const char* what, size_t a, size_t b) {
    checks++;
    if (!ok && fails++ < 20) printf("FAIL %s (%zu, %zu)\n", what, a, b);
}

/* ---- reference, written from the definition, one byte and one word at a time ---- */
static uint64_t r_rd(const uint8_t* p, int n) {
    uint64_t v = 0;
    while (n--) v = v * 256 + p[n];
    return v;
}
static void r_mul(uint64_t a, uint64_t b, uint64_t* l, uint64_t* h) { /* shift and add */
    uint64_t lo = 0, hi = 0;
    int i;
    for (i = 63; i >= 0; i--) {
        hi = (hi << 1) | (lo >> 63);
        lo <<= 1;
        if ((b >> i) & 1) {
            lo += a;
            hi += lo < a;
        }
    }
    *l = lo;
    *h = hi;
}
static uint64_t r_fold(uint64_t a, uint64_t b) {
    uint64_t lo, hi;
    r_mul(a, b, &lo, &hi);
    return lo ^ hi;
}
static zxh128_t r_end(uint64_t s0, uint64_t s1, uint64_t sum, size_t n, uint64_t seed) {
    const uint64_t G = 0x9E3779B97F4A7C15ULL;
    zxh128_t h;
    h.lo = r_fold((s0 + n * G) ^ zxh_k[50], s1 ^ (zxh_k[51] + seed));
    h.hi = r_fold((s0 + (n + sum) * G) ^ zxh_k[48], s1 ^ (zxh_k[49] + seed));
    return h;
}
static zxh128_t r_short(const uint8_t* p, size_t n, uint64_t seed) {
    const uint64_t* K = zxh_k;
    uint64_t s0 = 0, s1 = 0, sum = 0, u[24], v[24];
    int used[24] = {0};
    size_t i, m;
    if (n <= 16) {
        used[0] = 1;
        u[0] = n >= 8   ? r_rd(p, 8)
               : n >= 4 ? r_rd(p, 4)
               : n      ? p[0] + 256U * p[n / 2] + 65536U * p[n - 1]
                        : 0;
        v[0] = n >= 8 ? r_rd(p + n - 8, 8) : n >= 4 ? r_rd(p + n - 4, 4) : 0;
    } else {
        for (i = 0; i < 24; i++) { /* where does piece i come from? */
            size_t at = 0;
            if (n <= 128) {
                m = (n + 31) / 32;
                if (i % 2 == 0 && i / 2 < m) at = 8 * i, used[i] = 1;
                if (i % 2 == 1 && i > 1 && i / 2 < m) at = n - 8 * (i + 1), used[i] = 1;
            } else if (16 * i + 16 < n)
                at = 16 * i, used[i] = 1;
            if (i == 23) at = n - 16, used[i] = 1;
            if (!used[i]) continue;
            u[i] = r_rd(p + at, 8);
            v[i] = r_rd(p + at + 8, 8);
        }
    }
    for (i = 0; i < 24; i++)
        if (used[i]) {
            const uint64_t a = u[i] ^ (K[2 * i] + seed), b = v[i] ^ (K[2 * i + 1] + seed);
            uint64_t lo, hi;
            r_mul(a, b, &lo, &hi);
            s0 ^= lo ^ a;
            s1 += hi ^ b;
            sum += u[i] + v[i];
        }
    return r_end(s0, s1, sum, n, seed);
}
static zxh128_t r_mid(const uint8_t* p, size_t n, uint64_t seed) {
    const uint64_t m = 0xFFFFFFFFU, *K = zxh_k;
    uint64_t a[8], c[8] = {0}, s0 = 0, s1 = 0, sum = 0, lo, hi;
    size_t b, i, o;
    const size_t blocks = (n + 127) / 128;
    for (i = 0; i < 8; i++) a[i] = K[36 + i];
    for (b = 0; b < blocks; b++) {
        const size_t end = b + 1 == blocks, at = end ? n - 128 : 128 * b, key = end ? 35 : b;
        for (i = 0; i < 8; i++) {
            a[i] ^= a[i] << 7;
            for (o = 0; o < 2; o++) { /* product o: half o of the words of lane i ^ o */
                const size_t l = i ^ o;
                const uint64_t x = r_rd(p + at + 8 * l, 8) ^ K[key + l];
                const uint64_t y = (r_rd(p + at + 64 + 8 * l, 8) ^ K[key + 8 + l]) + seed;
                a[i] += ((x >> (32 * o)) & m) * ((y >> (32 * o)) & m);
            }
            a[i] += r_rd(p + at + 8 * (i ^ 1), 8); /* the first word, in the other lane */
            a[i] += r_rd(p + at + 64 + 8 * i, 4) << 32 | r_rd(p + at + 68 + 8 * i, 4);
            c[i] = 2 * c[i] + (a[i] >> 32);
        }
    }
    for (i = 0; i < 8; i += 2) {
        const uint64_t x = a[i] ^ K[i + 17], y = a[i + 1] ^ K[i + 16];
        r_mul(x, y, &lo, &hi);
        s0 ^= lo ^ x;
        s1 += hi ^ y;
        sum += a[i] + a[i + 1] + c[i] + c[i + 1];
    }
    return r_end(s0, s1, sum, n, seed);
}
static void r_step(uint64_t a[48], const uint8_t* p) {
    const uint64_t m = 0xFFFFFFFFU;
    uint64_t x[6][8];
    int row, k;
    for (k = 0; k < 48; k++) x[k / 8][k % 8] = a[k] ^ r_rd(p + 8 * k, 8);
    for (row = 0; row < 6; row++) /* an even row takes the odd lanes and the next odd row */
        for (k = 0; k < 8; k++) {
            const int odd = row % 2, c = row - odd, sh = 32 * (k % 2), e = k - k % 2 + !odd;
            a[8 * row + k] =
                x[(c + 2 + !odd) % 6][k] + ((x[c][e] >> sh) & m) * ((x[c + 1][e] >> sh) & m);
        }
}
static zxh128_t ref128(const uint8_t* p, size_t n, uint64_t seed) {
    const uint64_t* K = zxh_k;
    const uint64_t m = 0xFFFFFFFFU;
    uint64_t a[48], j[16], s0 = 0, s1 = 0;
    size_t i, q;
    if (n <= 192) return r_short(p, n, seed);
    if (n <= 640) return r_mid(p, n, seed);
    for (i = 0; i < 48; i++) a[i] = K[i] + seed;
    for (i = 0; i < (n - 1) / 384; i++) r_step(a, p + 384 * i);
    r_step(a, p + n - 384);
    for (i = 0; i < 16; i++) { /* lanes 0 to 7 come from the Y rows and the odd lanes */
        const size_t c = i % 8, e = c - c % 2 + (i < 8), sh = 32 * (c % 2);
        j[i] = 0;
        for (q = 0; q < 3; q++) {
            const uint64_t *X = a + 16 * q, *Y = a + 8 + 16 * ((q + 1) % 3);
            j[i] += (i < 8 ? Y[c] : X[c]) + ((X[e] >> sh) & m) * ((Y[e] >> sh) & m);
        }
    }
    for (i = 0; i < 16; i += 2) {
        const uint64_t x = j[i] ^ K[i + 1], y = j[i + 1] ^ K[i];
        uint64_t lo, hi;
        r_mul(x, y, &lo, &hi);
        s0 ^= lo ^ x;
        s1 += hi ^ y;
    }
    return r_end(s0, s1, 0, n, seed);
}

static void one(const uint8_t* src, size_t n, size_t align, uint64_t seed) {
    /* the input ends exactly at the end of its allocation */
    uint8_t* m = xmalloc(n + align + 1);
    uint8_t* p = m + align + 1;
    if (n) memcpy(p, src, n);
    {
        const zxh128_t r = ref128(p, n, seed), h = zxh128(p, n, seed);
        const uint64_t w = r.lo;
        check(h.lo == r.lo && h.hi == r.hi, "zxh128", n, align);
        check(zxh64(p, n, seed) == w, "backend != reference", n, align);
        check(zxh32(p, n, seed) == (uint32_t)(w ^ (w >> 32)), "zxh32", n, align);
    }
    free(m);
}
static void t_reference(void) {
    static const size_t big[] = {4096, 65536, 524288, 2097152};
    uint8_t* s = xmalloc(2097152 + 300);
    size_t n, i;
    int d;
    fill(s, 2097152 + 300);
    for (n = 0; n <= 2048; n++) {
        one(s, n, 15, 0);
        one(s + n, n, n % 64, rnd());
        one(s + n, n, (n * 7) % 64, n);
    }
    for (i = 0; i < 4; i++)
        for (d = -257; d <= 257; d += (d < -2 || d >= 2) ? 51 : 1)
            one(s, big[i] + (size_t)(long)d, i, rnd());
    memset(s, 0xFF, 4096);
    for (n = 0; n <= 4096; n += 61) one(s, n, 0, ~0ULL);
    free(s);
}

/* ---- streaming: however the data is cut, the result is that of the reference ---- */
static void feed(zxh_state_t* st, const uint8_t* p, size_t n) {
    /* the piece ends exactly at the end of its allocation, and is gone after the call */
    uint8_t* m = xmalloc(n + 1);
    if (n) memcpy(m + 1, p, n);
    zxh_update(st, n ? m + 1 : NULL, n);
    free(m);
}
static void same(const zxh_state_t* st, zxh128_t r, const char* what, size_t a, size_t b) {
    const zxh128_t h = zxh_digest128(st);
    check(h.lo == r.lo && h.hi == r.hi, what, a, b);
    check(zxh_digest64(st) == r.lo, what, a, b);
    check(zxh_digest32(st) == (uint32_t)(r.lo ^ (r.lo >> 32)), what, a, b);
}
static void t_streaming(void) {
    static const size_t top[] = {20, 500, 5000, 70000};
    enum { N = 200000 };
    uint8_t* s = xmalloc(N);
    zxh_state_t st, copy;
    size_t n, i, k, t;
    fill(s, N);
    memset(&st, 0xA5, sizeof st); /* zxh_init must not depend on what was there */
    zxh_init(&st, 7);
    same(&st, ref128(s, 0, 7), "stream, empty", 0, 0);
    for (n = 1; n <= 2000; n++) { /* one byte at a time, a digest after each */
        feed(&st, s + n - 1, 1);
        same(&st, ref128(s, n, 7), "stream, byte by byte", n, 0);
    }
    for (n = 0; n <= 1540; n++) { /* every cut in two, around the multiples of the stride */
        if ((n + 2) % 384 > 4 && n % 19) continue;
        for (i = 0; i <= n; i++) {
            zxh_init(&st, n);
            feed(&st, s, i);
            feed(&st, s + i, n - i);
            check(zxh_digest64(&st) == zxh64(s, n, n), "stream, two pieces", n, i);
        }
    }
    for (t = 0; t < 400; t++) { /* random pieces, empty ones included */
        const uint64_t seed = rnd();
        n = (size_t)(rnd() % (t % 4 ? 6000 : N));
        zxh_init(&st, seed);
        for (i = 0; i < n; i += k) {
            k = (size_t)(rnd() % top[rnd() % 4]);
            if (k > n - i) k = n - i;
            feed(&st, s + i, k);
        }
        same(&st, zxh128(s, n, seed), "stream, random pieces", n, t);
        copy = st; /* a copy goes its own way */
        feed(&copy, s, 1000);
        same(&st, zxh128(s, n, seed), "stream, state changed by its copy", n, t);
    }
    free(s);
}

/* ---- known answers ---- */
static uint64_t kat(void) {
    uint8_t b[1100];
    uint64_t acc = 0;
    size_t i;
    for (i = 0; i < sizeof b; i++) b[i] = (uint8_t)(i * 167 + 13);
    for (i = 0; i <= sizeof b; i++) acc = zxh64(b, i, acc);
    return acc;
}
/* zxh64 chained over lengths 0 to 1100; update it only when the definition changes */
#define KAT 0x5AD6E34D06C4A51CULL

static uint64_t kat128(void) {
    uint8_t b[1100];
    zxh128_t h = {0, 0};
    size_t i;
    for (i = 0; i < sizeof b; i++) b[i] = (uint8_t)(i * 167 + 13);
    for (i = 0; i <= sizeof b; i++) h = zxh128(b, i, h.lo ^ h.hi);
    return h.lo ^ h.hi;
}
/* zxh128 chained the same way through lo ^ hi; same rule */
#define KAT128 0xAED349DA8A0A1D60ULL

/* ---- corruption: each half of the 128-bit value must change (lo is zxh64) ---- */
static int differ(zxh128_t x, zxh128_t y) { return x.lo != y.lo && x.hi != y.hi; }
static void t_corruption(void) {
    static const size_t lens[] = {1,   3,   4,   7,   8,   9,    16,   17,   31,
                                  48,  100, 192, 193, 255, 256,  257,  384,  385,
                                  512, 640, 641, 768, 769, 1024, 1500, 4096, 5000};
    static uint8_t a[8192], b[8192];
    size_t l, i, j, r;
    int kind;
    for (l = 0; l < sizeof lens / sizeof *lens; l++) {
        const size_t n = lens[l];
        for (kind = 0; kind < 4; kind++) {
            const uint64_t seed = kind & 1 ? rnd() : 0;
            zxh128_t h;
            if (kind < 2)
                fill(a, n);
            else
                memset(a, kind == 2 ? 0 : 0xFF, n);
            h = zxh128(a, n, seed);
            memcpy(b, a, n);
#define CHANGED(what, x, y)                                                    \
    do {                                                                       \
        if (memcmp(a, b, n)) check(differ(zxh128(b, n, seed), h), what, x, y); \
        memcpy(b, a, n);                                                       \
    } while (0)
            for (i = 0; i < 8 * n; i++) {
                b[i / 8] ^= (uint8_t)(1U << (i % 8));
                CHANGED("bit flip", n, i);
            }
            /* same bit at every word distance: catches differences that cancel */
            for (i = 0; i < 8 * n; i += n > 1024 ? 7 : 1)
                for (j = 8; i / 8 + j < n; j += (j < 800 ? 8 : 128)) {
                    b[i / 8] ^= (uint8_t)(1U << (i % 8));
                    b[i / 8 + j] ^= (uint8_t)(1U << (i % 8));
                    CHANGED("bit pair", i, j);
                }
            for (r = 0; r < 20000; r++) { /* random pairs, bursts, runs, swaps, shifts */
                const size_t x = rnd() % n, y = rnd() % n, w = 1 + rnd() % (n < 600 ? n : 600);
                const size_t m = x + w <= n ? w : n - x;
                switch (r % 5) {
                    case 0:
                        b[x] ^= (uint8_t)(1U << (rnd() % 8));
                        b[y] ^= (uint8_t)(1U << (rnd() % 8));
                        break;
                    case 1:
                        fill(b + x, m < 16 ? m : 16);
                        break;
                    case 2:
                        memset(b + x, r % 2 ? 0 : 0xFF, m);
                        break;
                    case 3:
                        if (y + m <= n) {
                            memcpy(b + x, a + y, m);
                            memcpy(b + y, a + x, m);
                        }
                        break;
                    default:
                        memmove(b + x, a + x + 1, n - x - 1);
                        break;
                }
                CHANGED("random corruption", n, r % 5);
            }
            for (i = 16; i <= 1024; i = i == 256   ? 384
                                        : i == 384 ? 512
                                                   : i * 2) /* swap aligned pieces */
                for (j = 0; j + 2 * i <= n; j += i)
                    for (r = j + i; r + i <= n; r += i) {
                        memcpy(b + j, a + r, i);
                        memcpy(b + r, a + j, i);
                        CHANGED("swap", i, j);
                    }
            for (i = 0; i < n; i++) check(differ(zxh128(a, i, seed), h), "truncation", n, i);
            check(differ(zxh128(a, n, seed ^ 1), h) && differ(zxh128(a, n, seed + 1), h), "seed", n,
                  0);
        }
    }
}

/* ---- a public constant planted in any word must not hide a change elsewhere ---- */
static void t_planted(void) {
    static const size_t lens[] = {16, 24, 32, 64, 192, 193, 384, 640, 641, 768, 1024};
    uint8_t a[1024], b[1024];
    size_t l, at, c, v;
    int t;
    for (l = 0; l < sizeof lens / sizeof *lens; l++)
        for (at = 0; at + 8 <= lens[l]; at += 8)
            for (c = 0; c < 55; c++)
                for (v = 0; v < 2; v++) {
                    const uint64_t w = (c < 52    ? zxh_k[c]
                                        : c == 52 ? 0
                                        : c == 53 ? 1
                                                  : 0xFFFFFFFFU) ^
                                       (0 - (uint64_t)v);
                    for (t = 0; t < 24; t++) {
                        const uint64_t seed = t & 1 ? rnd() : 0;
                        size_t x = rnd() % lens[l];
                        if (x >= at && x < at + 8) continue;
                        fill(a, lens[l]);
                        memcpy(a + at, &w, 8);
                        memcpy(b, a, lens[l]);
                        b[x] ^= (uint8_t)(1 + rnd() % 255);
                        check(differ(zxh128(a, lens[l], seed), zxh128(b, lens[l], seed)), "planted",
                              at, x);
                    }
                }
}

/* ---- zxh32: as many collisions as chance among near-identical inputs ---- */
static int cmp32(const void* x, const void* y) {
    const uint32_t a = *(const uint32_t*)x, b = *(const uint32_t*)y;
    return (a > b) - (a < b);
}
/* ---- zxh128: no factor may hide the other one, nor the previous blocks ---- */
static int same128(const uint8_t* p, const uint8_t* q, size_t n, uint64_t seed) {
    const zxh128_t x = zxh128(p, n, seed), y = zxh128(q, n, seed);
    return x.lo == y.lo && x.hi == y.hi;
}
static void put_le64(uint8_t* p, uint64_t w) {
    int i;
    for (i = 0; i < 8; i++) p[i] = (uint8_t)(w >> (8 * i));
}
static const uint64_t factors[] = {0, 1, 2, 3, 0xFFFFFFFFU, 1ULL << 32, 0x100000001ULL, ~0ULL};
static void t_factors(void) {
    static const size_t lens[] = {16, 17, 32, 64, 128, 192};
    uint8_t p[192], q[192];
    size_t l, f, side, i;
    int t;
    for (l = 0; l < sizeof lens / sizeof *lens; l++)
        for (f = 0; f < sizeof factors / sizeof *factors; f++)
            for (side = 0; side < 2; side++)
                for (t = 0; t < 1000; t++) {
                    const size_t n = lens[l];
                    const uint64_t seed = t & 1 ? rnd() : 0;
                    fill(p, n);
                    put_le64(p + 8 * side, factors[f] ^ (zxh_k[side] + seed));
                    memcpy(q, p, n);
                    fill(q + 8 * !side, 8);
                    check(!same128(p, q, n, seed), "factor", n, side);
                    memcpy(q, p, n);
                    for (i = 0; i < 64 && t < 20; i++) {
                        q[8 * !side + i / 8] ^= (uint8_t)(1U << (i % 8));
                        check(!same128(p, q, n, seed), "factor, bit", n, i);
                        q[8 * !side + i / 8] ^= (uint8_t)(1U << (i % 8));
                    }
                }
}
/* Mid path: where block a starts. */
static size_t block_at(size_t n, size_t a) { return 128 * a + 128 >= n ? n - 128 : 128 * a; }
/* The word at c, times the one at c + 64, each under its key. */
static void plant(uint8_t* p, size_t n, size_t block, size_t c, int side, uint64_t f,
                  uint64_t seed) {
    const int end = 128 * block + 128 >= n;
    const size_t at = block_at(n, block), key = (end ? 35 : block) + c;
    put_le64(p + at + 8 * c + (side ? 64 : 0), side ? (f - seed) ^ zxh_k[key + 8] : f ^ zxh_k[key]);
}
static void t_factors_mid(void) {
    static const size_t lens[] = {200, 256, 384, 520, 640};
    uint8_t p[640], q[640];
    size_t l, f, a, b, c, i;
    int side;
    for (l = 0; l < sizeof lens / sizeof *lens; l++)
        for (a = 0; 128 * a < lens[l]; a++)
            for (c = 0; c < 8; c++)
                for (f = 0; f < sizeof factors / sizeof *factors; f++)
                    for (side = 0; side < 2; side++) {
                        const size_t n = lens[l];
                        const uint64_t seed = f & 1 ? rnd() : 0;
                        const size_t w = block_at(n, a) + 8 * c + (side ? 0 : 64);
                        fill(p, n);
                        plant(p, n, a, c, side, factors[f], seed);
                        memcpy(q, p, n);
                        for (i = 0; i < 64; i++) { /* one bit of the other word */
                            q[w + i / 8] ^= (uint8_t)(1U << (i % 8));
                            check(zxh64(p, n, seed) != zxh64(q, n, seed), "mid factor", w, i);
                            check(!same128(p, q, n, seed), "mid factor, zxh128", w, i);
                            q[w + i / 8] ^= (uint8_t)(1U << (i % 8));
                        }
                        for (b = a + 1; 128 * b < n; b++) /* opposite flips, equal factors */
                            for (i = 0; i < 64; i++) {
                                const size_t w2 = w + block_at(n, b) - block_at(n, a);
                                const uint8_t bit = (uint8_t)(1U << (i % 8));
                                const uint64_t ka =
                                    zxh_k[(128 * a + 128 >= n ? 35 : a) + c + (side ? 0 : 8)];
                                const uint64_t kb =
                                    zxh_k[(128 * b + 128 >= n ? 35 : b) + c + (side ? 0 : 8)];
                                plant(p, n, b, c, side, factors[f], seed);
                                put_le64(p + w2, ~r_rd(p + w, 8) ^ ka ^ kb);
                                memcpy(q, p, n);
                                q[w + i / 8] ^= bit;
                                q[w2 + i / 8] ^= bit;
                                if ((uint32_t)factors[f] &&
                                    factors[f] >> 32) /* known limit of zxh64 */
                                    check(zxh64(p, n, seed) != zxh64(q, n, seed), "mid pair", w,
                                          w2);
                                check(!same128(p, q, n, seed), "mid pair, zxh128", w, w2);
                            }
                    }
}

/* Two flips a multiple of the stride apart, deep inside constant data: finds a state
 * that decays on runs of zeros. */
static void t_long_runs(void) {
    static const uint8_t v[] = {0, 0xFF, 0x20, 0x80};
    enum { L = 65536 };
    static uint8_t b[L];
    size_t i, d;
    int k, s;
    for (k = 0; k < 4; k++)
        for (s = 0; s < 3; s++) {
            const uint64_t seed = s ? rnd() : 0;
            zxh128_t h;
            memset(b, v[k], L);
            h = zxh128(b, L, seed);
            for (i = 0; i < 2048; i++)
                for (d = 128; d <= 1536; d += 128) {
                    const size_t at = L - 4096 + i / 8;
                    const uint8_t m = (uint8_t)(1U << (i % 8));
                    b[at] ^= m;
                    b[at + d] ^= m;
                    check(differ(zxh128(b, L, seed), h), "pair in a long run", i, d);
                    b[at] ^= m;
                    b[at + d] ^= m;
                }
        }
}
/* Constant data of every length: the length alone must separate the results, and the
 * differences between consecutive lengths must look random too. */
static void t_lengths(void) {
    enum { N = 100000 };
    uint64_t* h = xmalloc(N * sizeof *h);
    uint32_t* g = xmalloc(N * sizeof *g);
    uint8_t* b = xmalloc(N);
    size_t i;
    int k, part;
    for (k = 0; k < 12; k++) { /* 0 to 3: lo, 4 to 7: hi, then 32 bits of each */
        const uint64_t seed = k & 1 ? rnd() : 0;
        memset(b, k & 2 ? 0xFF : 0, N);
        for (i = 0; i < N; i++) {
            const zxh128_t v = zxh128(b, i, seed);
            h[i] = k < 4 ? v.lo : k < 8 ? v.hi : (v.lo >> 32) | (v.hi << 32);
        }
        for (part = 0; part < 6;
             part++) { /* low half, high half, zxh32; then the same on differences */
            if (part == 3)
                for (i = 0; i + 1 < N; i++) h[i] ^= h[i + 1];
            long c = 0;
            for (i = 0; i < N; i++)
                g[i] = (uint32_t)(part % 3 == 0   ? h[i]
                                  : part % 3 == 1 ? h[i] >> 32
                                                  : h[i] ^ (h[i] >> 32));
            qsort(g, N, sizeof *g, cmp32);
            for (i = 1; i < N; i++) c += g[i] == g[i - 1];
            check(c <= 9, "constant data, collisions between lengths", (size_t)(10 * k + part),
                  (size_t)c); /* 1.2 expected */
        }
    }
    free(h);
    free(g);
    free(b);
}
static void birthday(size_t n) {
    enum { N = 4000000 };
    uint32_t* h = xmalloc(N * sizeof *h);
    uint8_t b[4096];
    size_t i;
    int mode;
    for (mode = 0; mode < 6; mode++) { /* 3 to 5: 0 to 2 again on 16 bits of each half of zxh128 */
        const int m = mode % 3;
        const double want = (double)N * (N - 1) / 2 / 4294967296.0;
        long c = 0;
        memset(b, 0, n);
        if (m == 1) fill(b, n);
        for (i = 0; i < N; i++) {
            /* a counter in the first or last word, or (mode 2) the seed alone */
            const uint32_t v = (uint32_t)i;
            if (m < 2) memcpy(b + (m ? n - 4 : 0), &v, 4);
            if (mode < 3)
                h[i] = zxh32(b, n, m == 2 ? i : 0);
            else {
                const zxh128_t w = zxh128(b, n, m == 2 ? i : 0);
                h[i] = (uint32_t)(w.lo >> 48) << 16 | (uint32_t)(w.hi >> 48);
            }
        }
        qsort(h, N, sizeof *h, cmp32);
        for (i = 1; i < N; i++) c += h[i] == h[i - 1];
        printf("  32 bits, len %4zu mode %d: %ld collisions, %.0f expected\n", n, mode, c, want);
        check(c < want * 1.15 && c > want * 0.85, "birthday", n, (size_t)mode); /* 6.5 sigma */
    }
    free(h);
}
static void t_birthday_16(void) { birthday(16); }
static void t_birthday_64(void) { birthday(64); }
static void t_birthday_256(void) { birthday(256); }
static void t_birthday_1024(void) { birthday(1024); }
static void t_birthday_4096(void) { birthday(4096); }

static void t_avalanche(void) {
    static const size_t lens[] = {8, 16, 40, 192, 193, 384, 640, 641, 1024};
    enum { T = 3000 };
    static int cnt[1024 * 8][128];
    size_t l, i;
    for (l = 0; l < sizeof lens / sizeof *lens; l++) {
        const size_t n = lens[l];
        double worst = 0;
        uint8_t b[1024];
        int t, o;
        memset(cnt, 0, sizeof cnt);
        for (t = 0; t < T; t++) {
            zxh128_t h;
            fill(b, n);
            h = zxh128(b, n, 0);
            for (i = 0; i < 8 * n; i++) {
                zxh128_t d;
                b[i / 8] ^= (uint8_t)(1U << (i % 8));
                d = zxh128(b, n, 0);
                d.lo ^= h.lo;
                d.hi ^= h.hi;
                b[i / 8] ^= (uint8_t)(1U << (i % 8));
                for (o = 0; o < 128; o++)
                    cnt[i][o] += (int)(((o < 64 ? d.lo : d.hi) >> (o % 64)) & 1);
            }
        }
        for (i = 0; i < 8 * n; i++)
            for (o = 0; o < 128; o++) {
                const double e = cnt[i][o] / (double)T - 0.5, m = e < 0 ? -e : e;
                if (m > worst) worst = m;
            }
        printf("  avalanche len %4zu: worst bias %.2f%%\n", n, 100 * worst);
        check(worst < 0.065, "avalanche", n, 0); /* 7 sigma */
    }
}

/* ---- the values published in docs/SPECIFICATION.md ---- */
static void t_known_answers(void) {
    static const struct {
        size_t n;
        uint64_t lo, hi;
    } v[] = {
        {0, 0xDB58C89DA514B48DULL, 0x8D2C5EC385471948ULL},
        {3, 0x8AEC2D1CD868E86AULL, 0x59EECC22BC76AB31ULL},
        {16, 0x8EB2C37FDE5FDA93ULL, 0x2AF5085C5EDF5B61ULL},
        {192, 0x60FBAB9CD4E02EF8ULL, 0x4548B734BEE16D40ULL},
        {193, 0xBB9E2281C841A4B2ULL, 0xA17B5DCFD44F073FULL},
        {384, 0xC58C33944EAF2704ULL, 0x00D44676EFD51216ULL},
        {640, 0xC4B629384FEF168AULL, 0xB48AB3073DB9E459ULL},
        {641, 0xF9B221D24D431C9EULL, 0x37281C72A89CBFE5ULL},
        {4096, 0x437ED128A55760B2ULL, 0x86190A3B90172965ULL},
    };
    uint8_t b[4096];
    const uint64_t k = kat(), k2 = kat128();
    size_t i;
    printf("  known answers 0x%016llX, 0x%016llX\n", (unsigned long long)k, (unsigned long long)k2);
    check(k == KAT, "known answer", 0, 0);
    check(k2 == KAT128, "known answer, zxh128", 0, 0);
    for (i = 0; i < sizeof b; i++) b[i] = (uint8_t)i;
    for (i = 0; i < sizeof v / sizeof *v; i++) {
        const zxh128_t h = zxh128(b, v[i].n, 0);
        if (h.lo != v[i].lo || h.hi != v[i].hi)
            printf("  {%zu, 0x%016llXULL, 0x%016llXULL},\n", v[i].n, (unsigned long long)h.lo,
                   (unsigned long long)h.hi);
        check(h.lo == v[i].lo && h.hi == v[i].hi, "published value", v[i].n, 0);
    }
}

static int cpu_ok(void) {
#if defined(ZXH_TEST_ASSUME_CPU)
    return 1; /* under an emulator that Windows does not see */
#elif defined(_WIN32) && defined(ZXH_AVX512)
    return IsProcessorFeaturePresent(41); /* PF_AVX512F_INSTRUCTIONS_AVAILABLE */
#elif defined(_WIN32) && defined(ZXH_AVX2)
    return IsProcessorFeaturePresent(40); /* PF_AVX2_INSTRUCTIONS_AVAILABLE */
#elif defined(ZXH_AVX512) && defined(__GNUC__)
    return __builtin_cpu_supports("avx512f") != 0;
#elif defined(ZXH_AVX2) && defined(__GNUC__)
    return __builtin_cpu_supports("avx2") != 0;
#else
    return 1;
#endif
}

int main(int argc, char** argv) {
    static const struct {
        const char* name;
        void (*run)(void);
    } cases[] = {
        {"known_answers", t_known_answers},
        {"reference", t_reference},
        {"streaming", t_streaming},
        {"corruption", t_corruption},
        {"planted", t_planted},
        {"factors", t_factors},
        {"factors_mid", t_factors_mid},
        {"long_runs", t_long_runs},
        {"lengths", t_lengths},
        {"birthday_16", t_birthday_16},
        {"birthday_64", t_birthday_64},
        {"birthday_256", t_birthday_256},
        {"birthday_1024", t_birthday_1024},
        {"birthday_4096", t_birthday_4096},
        {"avalanche", t_avalanche},
    };
    const size_t nc = sizeof cases / sizeof *cases;
    size_t i;
    int a, ran = 0;
    printf("backend %s\n", zxh_backend());
    if (!cpu_ok()) {
        printf("skipped: not supported by this CPU\n");
        return 77;
    }
    for (i = 0; i < nc; i++) {
        int wanted = argc < 2;
        for (a = 1; a < argc; a++) wanted |= !strcmp(argv[a], cases[i].name);
        if (!wanted) continue;
        rs = 88172645463325252ULL; /* a case gives the same result alone or with the others */
        cases[i].run();
        ran++;
    }
    if (ran < (argc < 2 ? (int)nc : argc - 1)) {
        printf("unknown case\n");
        return 2;
    }
    printf("%ld checks, %ld failures\n", checks, fails);
    return fails != 0;
}
