// SPDX-License-Identifier: BSD-3-Clause
/*
 * zxhash - Fast non-cryptographic checksum
 *
 * Copyright (c) Bertrand Lebonnois and contributors.
 */

/* zxhash against rapidhash, lanehash, XXH3-64, XXH3-128, XXH64 and memcpy. Median GB/s of the runs.
 */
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
#error "xxhash.h not found: install libxxhash-dev or set ZXH_XXHASH_DIR"
#endif
#endif
#define XXH_INLINE_ALL /* same compiler flags, hence same SIMD level, as the others */
#include <xxhash.h>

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

/* pieces of `size` bytes taken in turn from a working set of `set` bytes */
static void row(const char* where, const uint8_t* buf, size_t set, size_t size) {
    static const fn f[NF] = {f_memcpy, f_rapid, f_lane, f_xxh3, f_xxh64, f_zxh, f_xxh128, f_zxh128};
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
    printf("%-5s %8zu", where, size);
    for (t = 0; t < NF; t++) {
        qsort(g[t], RUNS, sizeof(double), cmp);
        printf(" %9.1f", g[t][RUNS / 2]);
    }
    printf("  ");
    for (t = 1; t < 5; t++) printf(" %6.2fx", g[5][RUNS / 2] / g[t][RUNS / 2]);
    printf(" %7.2fx", g[7][RUNS / 2] / g[6][RUNS / 2]);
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
    printf(
        "backend %s, rapidhash %s, lanehash %s, xxHash %d.%d.%d with XXH_VECTOR %d; median GB/s, "
        "then zxhash / each other hash, zxh128 / XXH3-128\n",
        zxh_backend(), BENCH_RAPIDHASH_REV, BENCH_LANEHASH_REV, XXH_VERSION_MAJOR,
        XXH_VERSION_MINOR, XXH_VERSION_RELEASE, (int)XXH_VECTOR);
    printf("%-5s %8s %9s %9s %9s %9s %9s %9s %9s %9s   %7s %7s %7s %7s %8s\n", "set", "size",
           "memcpy", "rapidhash", "lanehash", "XXH3-64", "XXH64", "zxhash", "XXH3-128", "zxh128",
           "/rapid", "/lane", "/XXH3", "/XXH64", "128/128");
    for (s = 64; s <= 32768; s *= 2) row("L1", buf, 32768, s);
    for (s = 4096; s <= (2U << 20); s *= 2) row("L2", buf, 2U << 20, s);
    for (s = 4096; s <= (2U << 20); s *= 8) row("DRAM", buf, dram, s);
    return 0;
}
