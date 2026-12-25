// SPDX-License-Identifier: BSD-3-Clause
/*
 * zxhash - Fast non-cryptographic checksum
 *
 * Copyright (c) Bertrand Lebonnois.
 */

/* The checks behind docs/DESIGN.md. From the root of the repository:
 *   cc -O3 -march=native -fopenmp -Isrc/lib tests/design/checks.c -o checks && ./checks
 * About a minute on two cores. "./checks NAME" runs one group: flips, errors, blocks, diffusion,
 * constant, seeds, mid. -fopenmp is optional: without it, the checks run on one core. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "zxhash.h"
#if defined(_OPENMP)
#include <omp.h>
#endif

static uint64_t rs = 0x123456789ABCDEFULL;
static uint64_t rnd(void) { /* splitmix64 */
    uint64_t z = (rs += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}
static void fill(uint8_t* p, size_t n) {
    for (size_t i = 0; i < n; i += 8) {
        uint64_t v = rnd();
        memcpy(p + i, &v, n - i < 8 ? n - i : 8);
    }
}
static uint32_t h32(uint64_t h) { return (uint32_t)(h ^ (h >> 32)); }

/* ---------- 1. single-bit flips ---------- */
static void flips(size_t len, int bias) {
    uint8_t* b = malloc(len + 1);
    fill(b, len);
    const uint64_t h0 = zxh64(b, len, 0);
    const zxh128_t H0 = zxh128(b, len, 0);
    long long n = 0, eq64 = 0, eq32 = 0, eqhi = 0, minpop = 64, pops = 0;
    long long cnt[64] = {0};
#pragma omp parallel reduction(+ : n, eq64, eq32, eqhi, pops, cnt[ : 64]) reduction(min : minpop)
    {
        uint8_t* c = malloc(len + 1);
        memcpy(c, b, len);
#pragma omp for schedule(dynamic, 64)
        for (long long bit = 0; bit < (long long)len * 8; bit++) {
            c[bit >> 3] ^= (uint8_t)(1U << (bit & 7));
            const zxh128_t H = zxh128(c, len, 0);
            c[bit >> 3] ^= (uint8_t)(1U << (bit & 7));
            const uint64_t d = H.lo ^ h0;
            n++;
            eq64 += d == 0;
            eq32 += h32(H.lo) == h32(h0);
            eqhi += H.hi == H0.hi;
            long long pc = __builtin_popcountll(d);
            pops += pc;
            if (pc < minpop) minpop = pc;
            if (bias)
                for (int i = 0; i < 64; i++) cnt[i] += (d >> i) & 1;
        }
        free(c);
    }
    double maxdev = 0;
    if (bias)
        for (int i = 0; i < 64; i++) {
            double f = (double)cnt[i] / n - 0.5;
            if (f < 0) f = -f;
            if (f > maxdev) maxdev = f;
        }
    printf(
        "flips len=%zu: %lld flips, zxh64 equal %lld, zxh32 equal %lld, zxh128.hi equal %lld, "
        "mean diff bits %.3f, min %lld",
        len, n, eq64, eq32, eqhi, (double)pops / n, minpop);
    if (bias) printf(", max output-bit bias %.4f", maxdev);
    printf("\n");
    free(b);
}

static void flips_short(void) { /* every length 1..1100, every bit */
    long long n = 0, eq64 = 0, eq32 = 0, minpop = 64;
    double pops = 0;
    uint8_t b[1200], c[1200];
    fill(b, sizeof b);
    for (size_t len = 1; len <= 1100; len++) {
        const uint64_t h0 = zxh64(b, len, 0);
        for (size_t bit = 0; bit < len * 8; bit++) {
            memcpy(c, b, len);
            c[bit >> 3] ^= (uint8_t)(1U << (bit & 7));
            const uint64_t d = zxh64(c, len, 0) ^ h0;
            n++;
            eq64 += d == 0;
            eq32 += h32(d ^ h0) == h32(h0);
            int pc = __builtin_popcountll(d);
            pops += pc;
            if (pc < minpop) minpop = pc;
        }
    }
    printf(
        "flips len=1..1100: %lld flips, zxh64 equal %lld, zxh32 equal %lld, mean diff bits %.3f, "
        "min %lld\n",
        n, eq64, eq32, pops / n, minpop);
}

/* ---------- 2. bursts, transpositions, double flips on 4 KiB ---------- */
static void bursts4k(void) {
    enum { L = 4096 };
    static uint8_t b[L];
    fill(b, L);
    const uint64_t h0 = zxh64(b, L, 0);
    long long n = 0, eq64 = 0, eq32 = 0;
#pragma omp parallel for reduction(+ : n, eq64, eq32) schedule(dynamic, 64)
    for (long long pos = 0; pos < L * 8; pos++) {
        uint8_t c[L];
        uint64_t s = 0xABCDEF ^ (uint64_t)pos * 0x9E3779B97F4A7C15ULL;
        for (int blen = 2; blen <= 64 && pos + blen <= L * 8; blen++) {
            memcpy(c, b, L);
            s = s * 6364136223846793005ULL + 1442695040888963407ULL;
            uint64_t pat = (s >> 1) | 1 | (blen == 64 ? 0 : 0);
            pat = blen == 64 ? (pat | (1ULL << 63))
                             : ((pat & ((1ULL << blen) - 1)) | (1ULL << (blen - 1)));
            for (int i = 0; i < blen; i++)
                if ((pat >> i) & 1) {
                    long long q = pos + i;
                    c[q >> 3] ^= (uint8_t)(1U << (q & 7));
                }
            const uint64_t h = zxh64(c, L, 0);
            n++;
            eq64 += h == h0;
            eq32 += h32(h) == h32(h0);
        }
    }
    printf("bursts 2..64 bits, 4 KiB, every position: %lld, zxh64 equal %lld, zxh32 equal %lld\n",
           n, eq64, eq32);

    n = eq64 = eq32 = 0;
#pragma omp parallel for reduction(+ : n, eq64, eq32) schedule(dynamic, 4)
    for (int i = 0; i < L / 8; i++) {
        uint8_t c[L];
        for (int j = i + 1; j < L / 8; j++) {
            memcpy(c, b, L);
            memcpy(c + 8 * i, b + 8 * j, 8);
            memcpy(c + 8 * j, b + 8 * i, 8);
            const uint64_t h = zxh64(c, L, 0);
            n++;
            eq64 += h == h0;
            eq32 += h32(h) == h32(h0);
        }
    }
    printf(
        "swaps of two 8-byte words, 4 KiB, every pair: %lld, zxh64 equal %lld, zxh32 equal %lld\n",
        n, eq64, eq32);

    const long long T = 40000000;
    n = eq64 = eq32 = 0;
#pragma omp parallel reduction(+ : n, eq64, eq32)
    {
        uint8_t c[L];
        memcpy(c, b, L);
        uint64_t s = 0x5151;
#if defined(_OPENMP)
        s += (uint64_t)omp_get_thread_num() * 0x9E3779B97F4A7C15ULL;
#endif
#pragma omp for
        for (long long t = 0; t < T; t++) {
            s = s * 6364136223846793005ULL + 1442695040888963407ULL;
            unsigned x = (unsigned)(s >> 33) % (L * 8), y = (unsigned)(s >> 7) % (L * 8);
            if (x == y) continue;
            c[x >> 3] ^= (uint8_t)(1U << (x & 7));
            c[y >> 3] ^= (uint8_t)(1U << (y & 7));
            const uint64_t h = zxh64(c, L, 0);
            c[x >> 3] ^= (uint8_t)(1U << (x & 7));
            c[y >> 3] ^= (uint8_t)(1U << (y & 7));
            n++;
            eq64 += h == h0;
            eq32 += h32(h) == h32(h0);
        }
    }
    printf("random double flips, 4 KiB: %lld, zxh64 equal %lld, zxh32 equal %lld\n", n, eq64, eq32);
}

/* ---------- 3. block-level errors on 512 KiB ---------- */
static void blocks512k(void) {
    enum { L = 512 * 1024 };
    uint8_t* b = malloc(L);
    uint8_t* c = malloc(L);
    fill(b, L);
    const uint64_t h0 = zxh64(b, L, 0);
    long long n = 0, eq = 0, eq32 = 0;
#define CHECK()                            \
    do {                                   \
        const uint64_t h = zxh64(c, L, 0); \
        n++;                               \
        eq += h == h0;                     \
        eq32 += h32(h) == h32(h0);         \
        memcpy(c, b, L);                   \
    } while (0)
    memcpy(c, b, L);
    for (int i = 0; i + 768 <= L; i += 384) {
        memcpy(c + i, b + i + 384, 384);
        memcpy(c + i + 384, b + i, 384);
        CHECK();
    }
    for (int i = 0; i + 8192 <= L; i += 4096) {
        memcpy(c + i, b + i + 4096, 4096);
        memcpy(c + i + 4096, b + i, 4096);
        CHECK();
    }
    for (int i = 0; i < L; i += 512) {
        memset(c + i, 0, 512);
        CHECK();
    }
    for (int i = 0; i + 1024 <= L; i += 512) {
        memcpy(c + i + 512, b + i, 512);
        CHECK();
    }
    for (int i = 0; i < L; i += 4096) {
        memset(c + i, 0xFF, 4096);
        CHECK();
    }
    printf(
        "512 KiB block errors (swapped strides/pages, zeroed/duplicated sectors, 0xFF pages): "
        "%lld, zxh64 equal %lld, zxh32 equal %lld\n",
        n, eq, eq32);
    free(b);
    free(c);
}

/* ---------- 4. internal state: independence, diffusion, constant inputs ---------- */
static int group_of(int lane) { return (lane % 8) / 2; } /* k/2 in the spec, 0..3 */

static void diffusion(void) {
    enum { T = 200000, S = 16 };
    static uint8_t d[S * 384];
    long long lanes[S + 1] = {0}, bits[S + 1] = {0}, minl[S + 1], zero = 0, outside = 0;
    for (int t = 0; t <= S; t++) minl[t] = 99;
    for (long long tr = 0; tr < T; tr++) {
        uint64_t a[48], b[48];
        for (int i = 0; i < 48; i++) a[i] = rnd();
        fill(d, sizeof d);
        memcpy(b, a, sizeof a);
        const int bit = (int)(rnd() % 3072), lane = bit / 64;
        b[lane] ^= 1ULL << (bit % 64); /* the same as a flip in the data of the next stride */
        for (int t = 1; t <= S; t++) {
            zxh_strides(a, d + 384 * (t - 1), 1);
            zxh_strides(b, d + 384 * (t - 1), 1);
            int nl = 0, nb = 0;
            for (int i = 0; i < 48; i++) {
                const uint64_t x = a[i] ^ b[i];
                if (x) {
                    nl++;
                    if (group_of(i) != group_of(lane)) outside++;
                }
                nb += __builtin_popcountll(x);
            }
            lanes[t] += nl;
            bits[t] += nb;
            if (nl < minl[t]) minl[t] = nl;
            zero += nl == 0;
        }
    }
    printf("diffusion of one flipped state bit, %d trials (12 lanes = 768 bits per group):\n", T);
    for (int t = 1; t <= S; t++)
        if (t <= 6 || t == 8 || t == 16)
            printf("  after %2d strides: mean lanes %.2f (min %lld), mean bits %.1f\n", t,
                   (double)lanes[t] / T, minl[t], (double)bits[t] / T);
    printf("  differences that vanished: %lld; differing lanes outside the group: %lld\n", zero,
           outside);
}

static void constant(const char* name, const uint8_t* stride) {
    enum { SEEDS = 4096 };
    static const int marks[] = {1, 16, 256, 4096, 65536};
    static uint32_t ones[5][3072];
    memset(ones, 0, sizeof ones);
    long long lowzero[5] = {0};
#pragma omp parallel for reduction(+ : lowzero[ : 5]) schedule(static)
    for (int s = 0; s < SEEDS; s++) {
        uint64_t a[48];
        const uint64_t seed = (uint64_t)s * 0x9E3779B97F4A7C15ULL + 12345;
        for (int i = 0; i < 48; i++) a[i] = zxh_k[i] + seed;
        int done = 0;
        for (int m = 0; m < 5; m++) {
            for (; done < marks[m]; done++) zxh_strides(a, stride, 1);
            for (int i = 0; i < 48; i++) {
                if ((uint32_t)a[i] == 0 || (a[i] >> 32) == 0) lowzero[m]++;
                for (int j = 0; j < 64; j++)
                    if ((a[i] >> j) & 1) {
#pragma omp atomic
                        ones[m][i * 64 + j]++;
                    }
            }
        }
    }
    printf(
        "constant input '%s', %d seeds, max |share of ones - 0.5| over the 3072 state bits "
        "(random: about 0.03):",
        name, SEEDS);
    for (int m = 0; m < 5; m++) {
        double mx = 0;
        for (int i = 0; i < 3072; i++) {
            double f = (double)ones[m][i] / SEEDS - 0.5;
            if (f < 0) f = -f;
            if (f > mx) mx = f;
        }
        printf(" %d: %.4f", marks[m], mx);
    }
    printf("; zero 32-bit halves: %lld %lld %lld %lld %lld\n", lowzero[0], lowzero[1], lowzero[2],
           lowzero[3], lowzero[4]);
}

static void constants(void) {
    static uint8_t z[384], f[384], r[384];
    memset(f, 0xFF, sizeof f);
    fill(r, sizeof r);
    constant("zeros", z);
    constant("0xFF", f);
    constant("one random stride repeated", r);
}

/* ---------- 5. seeds: all-zero inputs under many seeds ---------- */
static void seeds(void) {
    static uint8_t z[4096];
    static const size_t lens[] = {0, 8, 64, 193, 641, 768, 1024, 1536, 4096};
    const int N = 1 << 20;
    for (int mode = 0; mode < 2; mode++)
        for (unsigned li = 0; li < sizeof lens / sizeof *lens; li++) {
            unsigned c[128] = {0};
            for (int s = 0; s < N; s++) {
                const zxh128_t h = zxh128(z, lens[li], mode ? rnd() : (uint64_t)s);
                for (int i = 0; i < 64; i++) {
                    c[i] += (h.lo >> i) & 1;
                    c[64 + i] += (h.hi >> i) & 1;
                }
            }
            double mx = 0;
            for (int i = 0; i < 128; i++) {
                double f = (double)c[i] / N - 0.5;
                if (f < 0) f = -f;
                if (f > mx) mx = f;
            }
            printf(
                "%s seeds, zeros, len %4zu: max bias of the 128 output bits %.5f (random: about "
                "0.0014)\n",
                mode ? "random" : "sequential", lens[li], mx);
        }
}

/* ---------- 6. 193 to 640 bytes: inputs built so that a factor erases a chain, see Known
 * weaknesses ---------- */
static int cmp64(const void* x, const void* y) {
    const uint64_t a = *(const uint64_t*)x, b = *(const uint64_t*)y;
    return (a > b) - (a < b);
}
static void mid(void) {
    enum { N = 1000 };
    static uint64_t h[N];
    for (int side = 0; side < 2; side++)
        for (uint64_t f = 0; f < 2; f++) {
            int distinct = 1;
            for (int t = 0; t < N; t++) {
                uint8_t q[256];
                uint64_t u, v, x, y, w;
                for (int i = 0; i < 256; i++) q[i] = (uint8_t)(i * 7 + 1);
                for (int i = 0; i < 16; i++) q[i] ^= (uint8_t)((t + 1) * (2 * i + 1) >> i % 4);
                u = zxh_le64(q) ^ zxh_k[0];
                v = zxh_le64(q + 8) ^ zxh_k[1];
                zxh_mul(u, v, &x, &y);
                w = f ^ (side ? y + v : x ^ u); /* makes factor a or b of block 1 equal to f */
                for (int i = 0; i < 8; i++) q[64 + 8 * side + i] = (uint8_t)(w >> 8 * i);
                h[t] = zxh64(q, 256, 0);
            }
            qsort(h, N, sizeof *h, cmp64);
            for (int t = 1; t < N; t++) distinct += h[t] != h[t - 1];
            printf("len 256, seed 0, factor %c = %d in block 1: %d different zxh64 for %d inputs\n",
                   side ? 'b' : 'a', (int)f, distinct, N);
        }
}

static void all_flips(void) {
    flips_short();
    flips(4096, 1);
    flips(65536, 1);
    flips(512 * 1024, 0);
}

int main(int argc, char** argv) {
    static const struct {
        const char* name;
        void (*run)(void);
    } groups[] = {{"flips", all_flips},
                  {"errors", bursts4k},
                  {"blocks", blocks512k},
                  {"diffusion", diffusion},
                  {"constant", constants},
                  {"seeds", seeds},
                  {"mid", mid}};
    int ran = 0;
    for (size_t i = 0; i < sizeof groups / sizeof *groups; i++)
        if (argc < 2 || !strcmp(argv[1], "all") || !strcmp(argv[1], groups[i].name)) {
            groups[i].run();
            ran++;
        }
    if (!ran) {
        fprintf(stderr, "unknown group %s\n", argv[1]);
        return 2;
    }
    return 0;
}
