// SPDX-License-Identifier: BSD-3-Clause
/*
 * zxhash - Fast non-cryptographic checksum
 *
 * Copyright (c) Bertrand Lebonnois.
 */

/* zxhash against rapidhash, lanehash, XXH3-64, XXH3-128, XXH64 and memcpy. Median GB/s of the runs,
 * printed as Markdown. */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "lanehash.h"
#include "rapidhash.h"
#include "zxhash.h"

#if defined(__has_include)
#if !__has_include(<xxhash.h>)
#error "xxhash.h not found: build with CMake or set the include path"
#endif
#endif
#define XXH_INLINE_ALL /* same compiler flags, hence same SIMD level, as the others */
#include <xxhash.h>

/* SIMD code used by XXH3 */
static const char* xxh_backend(void) {
    switch ((int)XXH_VECTOR) {
        case XXH_SCALAR:
            return "scalar";
        case XXH_SSE2:
            return "sse2";
        case XXH_AVX2:
            return "avx2";
        case XXH_AVX512:
            return "avx512";
        case XXH_NEON:
            return "neon";
        case XXH_SVE:
            return "sve";
        default:
            return "other";
    }
}

/* stream.c: a separate file, because clang makes XXH3_64bits() about twice slower when the
 * streaming functions of XXH3 are used in the same one. */
uint64_t stream_zxh(const uint8_t* p, size_t total, size_t size);
uint64_t stream_xxh3(const uint8_t* p, size_t total, size_t size);

#define NOINLINE __attribute__((noinline))
#define RUNS 21
#define NF 8
typedef uint64_t (*fn)(const void*, size_t, uint64_t);
static uint8_t* sinkbuf;

static NOINLINE uint64_t f_memcpy(const void* p, size_t n, uint64_t s) {
    memcpy(sinkbuf, p, n);
    __asm__ volatile("" : : "r"(sinkbuf) : "memory");
    return s;
}
static NOINLINE uint64_t f_rapid(const void* p, size_t n, uint64_t s) {
    return rapidhash_withSeed(p, n, s);
}
static NOINLINE uint64_t f_lane(const void* p, size_t n, uint64_t s) { return lanehash64(p, n, s); }
static NOINLINE uint64_t f_zxh(const void* p, size_t n, uint64_t s) { return zxh64(p, n, s); }

/* XXH3 without its seed: a seed would make it derive a new 192-byte secret on every call. The
 * address depends on s instead, so that it waits for the previous hash as the others do. */
static volatile uint64_t nil = 0;
static NOINLINE uint64_t f_xxh3(const void* p, size_t n, uint64_t s) {
    return XXH3_64bits((const uint8_t*)p + (size_t)(s & nil), n);
}
static NOINLINE uint64_t f_xxh128(const void* p, size_t n, uint64_t s) {
    const XXH128_hash_t h = XXH3_128bits((const uint8_t*)p + (size_t)(s & nil), n);
    return h.low64 ^ h.high64;
}
static NOINLINE uint64_t f_zxh128(const void* p, size_t n, uint64_t s) {
    const zxh128_t h = zxh128(p, n, s);
    return h.lo ^ h.hi;
}
static NOINLINE uint64_t f_xxh64(const void* p, size_t n, uint64_t s) { return XXH64(p, n, s); }

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + 1e-9 * (double)t.tv_nsec;
}
static int cmp(const void* a, const void* b) {
    const double x = *(const double*)a, y = *(const double*)b;
    return (x > y) - (x < y);
}

/* One table: the speed on chunks of `size` bytes taken in turn from a working set of `set`. */
static void title(const char* where) {
    printf("\n## %s\n\n", where);
    printf("| %8s | %9s | %9s | %9s | %9s | %9s | %7s | %9s | %9s | %7s | %7s |\n", "chunk",
           "zxh64", "rapidhash", "lanehash", "XXH3-64", "XXH64", "vs best", "zxh128", "XXH3-128",
           "vs best", "memcpy");
    printf(
        "|---------:|----------:|----------:|----------:|----------:|----------:|--------:|"
        "----------:|----------:|--------:|--------:|\n");
}
static void label(size_t size) {
    if (size < 1024)
        printf("| %6zu B |", size);
    else if (size < (1U << 20))
        printf("| %4zu KiB |", size >> 10);
    else
        printf("| %4zu MiB |", size >> 20);
}
/* The speeds of zxhash, then of n - 1 others, the fastest in bold, and zxhash against the best
 * of the others. */
static void group(const double* m, int n) {
    double best = 0;
    int t;
    for (t = 1; t < n; t++)
        if (m[t] > best) best = m[t];
    for (t = 0; t < n; t++) {
        const int fastest = t ? m[t] >= best && best > m[0] : m[0] >= best;
        char cell[32];
        snprintf(cell, sizeof cell, fastest ? "**%.1f**" : "%.1f", m[t]);
        printf(" %9s |", cell);
    }
    printf(" %+5.0f %% |", 100 * (m[0] / best - 1));
}

static void row(const uint8_t* buf, size_t set, size_t size) {
    /* the 64-bit hashes first, zxh64 before the others */
    static const fn f[NF] = {f_zxh, f_rapid, f_lane, f_xxh3, f_xxh64, f_zxh128, f_xxh128, f_memcpy};
    double m[NF];
    static double g[NF][RUNS];
    static volatile uint64_t sink;
    const size_t n = set / size, total = set > (32U << 20) ? set : (32U << 20);
    int r, t;
    for (r = 0; r < RUNS; r++)
        for (t = 0; t < NF; t++) { /* interleaved, so that drift hits every function */
            size_t done = 0, i = 0;
            uint64_t h = 0;
            const double t0 = now();
            for (; done < total; done += size) {
                h += f[t](buf + i * size, size, h);
                if (++i == n) i = 0;
            }
            g[t][r] = (double)done / (now() - t0) / 1e9;
            sink ^= h;
        }
    for (t = 0; t < NF; t++) {
        qsort(g[t], RUNS, sizeof(double), cmp);
        m[t] = g[t][RUNS / 2];
    }
    label(size);
    group(m, 5);
    group(m + 5, 2);
    printf(" %7.1f |\n", m[7]);
}

/* 512 KiB given to the streaming functions in pieces of `size` bytes */
static void stream_row(const uint8_t* buf, size_t size) {
    static uint64_t (*const f[2])(const uint8_t*, size_t, size_t) = {stream_zxh, stream_xxh3};
    static double g[2][RUNS];
    static volatile uint64_t sink;
    const size_t total = 512U << 10;
    double m[2];
    int r, t, i;
    for (r = 0; r < RUNS; r++)
        for (t = 0; t < 2; t++) {
            const double t0 = now();
            for (i = 0; i < 32; i++) sink ^= f[t](buf, total, size);
            g[t][r] = 32.0 * (double)total / (now() - t0) / 1e9;
        }
    for (t = 0; t < 2; t++) {
        qsort(g[t], RUNS, sizeof(double), cmp);
        m[t] = g[t][RUNS / 2];
    }
    label(size);
    group(m, 2);
    printf("\n");
}

int main(void) {
    const size_t dram = (size_t)512 << 20;
    uint8_t* buf = malloc(dram);
    size_t i, s;
    sinkbuf = malloc(2U << 20);
    if (!buf || !sinkbuf) return 1;
    memset(sinkbuf, 1, 2U << 20);
    for (i = 0; i < dram; i++) buf[i] = (uint8_t)((i * 2654435761U) >> 13);
    printf("# zxhash benchmark\n\nBackend %s, ", zxh_backend());
    printf("against rapidhash %s, lanehash %s, xxHash %d.%d.%d (XXH3 %s)\n\n", BENCH_RAPIDHASH_REV,
           BENCH_LANEHASH_REV, XXH_VERSION_MAJOR, XXH_VERSION_MINOR, XXH_VERSION_RELEASE,
           xxh_backend());
    printf("GB/s, higher is better. Bold: fastest of its group.\n");
    printf("vs best = zxhash against the fastest of the others: 64-bit hashes, then 128-bit.\n");
    title("Data in L1 cache (32 KiB in total)");
    for (s = 64; s <= 32768; s *= 2) row(buf, 32768, s);
    title("Data in L2 cache (2 MiB in total)");
    for (s = 4096; s <= (2U << 20); s *= 2) row(buf, 2U << 20, s);
    title("Data in memory (512 MiB in total)");
    for (s = 4096; s <= (2U << 20); s *= 8) row(buf, dram, s);
    printf("\n## Streaming, 512 KiB given in pieces\n\n");
    printf("| %8s | %9s | %9s | %7s |\n", "piece", "zxh64", "XXH3-64", "vs best");
    printf("|---------:|----------:|----------:|--------:|\n");
    for (s = 64; s <= 65536; s *= 4) stream_row(buf, s);
    return 0;
}
