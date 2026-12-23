// SPDX-License-Identifier: BSD-3-Clause
/*
 * zxhash - Fast non-cryptographic checksum
 *
 * Copyright (c) Bertrand Lebonnois.
 */

/* zxhash against rapidhash, lanehash, XXH3-64, XXH3-128, XXH64 and memcpy. Median GB/s of the runs,
 * printed as Markdown. */
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE /* sysctlbyname() */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#elif defined(__APPLE__)
#include <sys/sysctl.h>
#else
#include <unistd.h>
#endif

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

/* For each system: machine_name() writes the name of the CPU, and level_size() gives the bytes of
 * the data cache of a level, 1 to 3, or of the memory for level 0. "" and 0 if not known. */
#if defined(_WIN32)
static void machine_name(char* name, size_t size) {
    DWORD n = (DWORD)size;
    if (RegGetValueA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
                     "ProcessorNameString", RRF_RT_REG_SZ, NULL, name, &n) != ERROR_SUCCESS)
        name[0] = 0;
}
static uint64_t level_size(int level) {
    SYSTEM_LOGICAL_PROCESSOR_INFORMATION* info;
    uint64_t best = 0; /* that of the fast cores when they differ */
    DWORD size = 0, i;
    if (!level) {
        MEMORYSTATUSEX m;
        m.dwLength = sizeof m;
        return GlobalMemoryStatusEx(&m) ? m.ullTotalPhys : 0;
    }
    GetLogicalProcessorInformation(NULL, &size);
    info = malloc(size);
    if (info && GetLogicalProcessorInformation(info, &size))
        for (i = 0; i < size / sizeof *info; i++)
            if (info[i].Relationship == RelationCache && info[i].Cache.Level == level &&
                info[i].Cache.Type != CacheInstruction && info[i].Cache.Size > best)
                best = info[i].Cache.Size;
    free(info);
    return best;
}
#elif defined(__APPLE__)
static void machine_name(char* name, size_t size) {
    if (sysctlbyname("machdep.cpu.brand_string", name, &size, NULL, 0)) name[0] = 0;
}
static uint64_t level_size(int level) {
    /* perflevel0: the fast cores, where the benchmark runs. Intel Macs only have the others. */
    static const char* const names[4][2] = {{"hw.memsize", "hw.memsize"},
                                            {"hw.perflevel0.l1dcachesize", "hw.l1dcachesize"},
                                            {"hw.perflevel0.l2cachesize", "hw.l2cachesize"},
                                            {"hw.perflevel0.l3cachesize", "hw.l3cachesize"}};
    int i;
    for (i = 0; i < 2; i++) {
        uint64_t v = 0; /* little-endian: right for 32-bit values too */
        size_t size = sizeof v;
        if (!sysctlbyname(names[level][i], &v, &size, NULL, 0) && v) return v;
    }
    return 0;
}
#else
/* First line printed by a command. */
static void first_line(const char* command, char* line, size_t size) {
    FILE* const f = popen(command, "r");
    line[0] = 0;
    if (!f) return;
    if (!fgets(line, (int)size, f)) line[0] = 0;
    while (fgetc(f) != EOF) {
    }
    pclose(f);
    line[strcspn(line, "\n")] = 0;
}
static void machine_name(char* name, size_t size) {
    first_line("LC_ALL=C lscpu 2>/dev/null | sed -n 's/^ *Model name: *//p'", name, size);
}
static uint64_t level_size(int level) {
    char command[128], line[32];
    if (!level) {
        const long pages = sysconf(_SC_PHYS_PAGES), page = sysconf(_SC_PAGESIZE);
        return pages > 0 && page > 0 ? (uint64_t)pages * (uint64_t)page : 0;
    }
    snprintf(command, sizeof command,
             "LC_ALL=C lscpu -B -C=NAME,ONE-SIZE 2>/dev/null | sed -n 's/^ *L%dd* *//p'", level);
    first_line(command, line, sizeof line);
    return strtoull(line, NULL, 10);
}
#endif

/* "Intel(R) Xeon(R) Platinum 8581C CPU @ 2.10GHz" gives "Intel Xeon Platinum 8581C", and
 * "AMD EPYC 7B13 64-Core Processor" gives "AMD EPYC 7B13". */
static const char* cpu_name(void) {
    static const char* const marks[] = {"(R)", "(TM)", "(r)", "(tm)"};
    static const char* const ends[] = {" CPU", " @", "-Core", " Processor"};
    static char name[128];
    char *p, *out = name;
    size_t i;
    machine_name(name, sizeof name - 1);
    for (i = 0; i < sizeof marks / sizeof *marks; i++)
        while ((p = strstr(name, marks[i])) != NULL)
            memmove(p, p + strlen(marks[i]), strlen(p + strlen(marks[i])) + 1);
    for (i = 0; i < sizeof ends / sizeof *ends; i++)
        if ((p = strstr(name, ends[i])) != NULL) {
            if (*p == '-') /* the number of cores goes too */
                while (p > name && *p != ' ') p--;
            *p = 0;
        }
    for (p = name; *p; p++) /* single spaces, none at the ends */
        if (*p != ' ' || (out != name && out[-1] != ' ')) *out++ = *p;
    if (out > name && out[-1] == ' ') out--;
    *out = 0;
    return name;
}

/* The size after `before`, or nothing if it is not known. */
static void print_level(const char* before, int level) {
    const double v = (double)level_size(level);
    if (v <= 0) return;
    printf("%s", before);
    if (v < 1048576)
        printf("%.0f KB", v / 1024);
    else if (v < 1073741824)
        printf("%.4g MB", v / 1048576);
    else
        printf("%.0f GB", v / 1073741824);
}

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

/* A backend in capitals with the width of its registers: "avx2" gives "AVX2 256-bit". */
static void print_backend(const char* name) {
    const char* p;
    for (p = name; *p; p++) putchar(*p >= 'a' && *p <= 'z' ? *p - 'a' + 'A' : *p);
    if (!strcmp(name, "sve") || !strcmp(name, "other")) return; /* depends on the CPU */
    printf(" %d-bit", !strcmp(name, "avx512")   ? 512
                      : !strcmp(name, "avx2")   ? 256
                      : !strcmp(name, "scalar") ? 64
                                                : 128);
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

/* One table: the speed on chunks of `size` bytes taken in turn from a working set of `set`.
 * `level` is that of the cache, 0 for the memory: its real size ends the title. */
static void title(const char* where, int level) {
    printf("\n## %s", where);
    print_level(level ? "; CPU: " : "; machine: ", level);
    if (level == 2) print_level(", L3: ", 3);
    printf(")\n\n");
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
        printf("| %5zu KB |", size >> 10);
    else
        printf("| %5zu MB |", size >> 20);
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

/* 512 KB given to the streaming functions in pieces of `size` bytes */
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
    const char* const cpu = cpu_name();
    size_t i, s;
    sinkbuf = malloc(2U << 20);
    if (!buf || !sinkbuf) return 1;
    memset(sinkbuf, 1, 2U << 20);
    for (i = 0; i < dram; i++) buf[i] = (uint8_t)((i * 2654435761U) >> 13);
    printf("# zxhash benchmark\n\n%s%s", cpu, *cpu ? ", " : "");
    print_backend(zxh_backend());
    printf(", against rapidhash %s, lanehash %s, xxHash %d.%d.%d (XXH3 ", BENCH_RAPIDHASH_REV,
           BENCH_LANEHASH_REV, XXH_VERSION_MAJOR, XXH_VERSION_MINOR, XXH_VERSION_RELEASE);
    print_backend(xxh_backend());
    printf(")\n\n");
    printf("GB/s, higher is better. Bold: fastest of its group.\n");
    printf("In titles: size of the data, then of the cache or memory.\n");
    printf("vs best = zxhash against the fastest of the others: 64-bit hashes, then 128-bit.\n");
    title("Data in L1 cache (32 KB", 1);
    for (s = 64; s <= 32768; s *= 2) row(buf, 32768, s);
    title("Data in L2 cache (2 MB", 2);
    for (s = 4096; s <= (2U << 20); s *= 2) row(buf, 2U << 20, s);
    title("Data in memory (512 MB", 0);
    for (s = 4096; s <= (2U << 20); s *= 8) row(buf, dram, s);
    printf("\n## Streaming, 512 KB given in pieces\n\n");
    printf("| %8s | %9s | %9s | %7s |\n", "piece", "zxh64", "XXH3-64", "vs best");
    printf("|---------:|----------:|----------:|--------:|\n");
    for (s = 64; s <= 65536; s *= 4) stream_row(buf, s);
    return 0;
}
