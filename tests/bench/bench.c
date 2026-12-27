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
#include <math.h>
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

/* The compiler changes some results a lot, such as those of XXH3 in streaming. */
static void print_compiler(void) {
#if defined(__apple_build_version__)
    printf("Apple clang %d.%d.%d", __clang_major__, __clang_minor__, __clang_patchlevel__);
#elif defined(__clang__)
    printf("clang %d.%d.%d", __clang_major__, __clang_minor__, __clang_patchlevel__);
#elif defined(__GNUC__)
    printf("GCC %d.%d.%d", __GNUC__, __GNUC_MINOR__, __GNUC_PATCHLEVEL__);
#else
    printf("unknown compiler");
#endif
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
        case XXH_RVV:
            return "rvv";
        case XXH_LSX:
            return "lsx";
        case XXH_LASX:
            return "lasx";
        default:
            return "other";
    }
}

/* A backend in capitals with the width of its registers: "avx2" gives "AVX2 256-bit". */
static void print_backend(const char* name) {
    const char* p;
    for (p = name; *p; p++) putchar(*p >= 'a' && *p <= 'z' ? *p - 'a' + 'A' : *p);
    /* depends on the CPU */
    if (!strcmp(name, "sve") || !strcmp(name, "rvv") || !strcmp(name, "other")) return;
    printf(" %d-bit", !strcmp(name, "avx512")   ? 512
                      : !strcmp(name, "avx2")   ? 256
                      : !strcmp(name, "lasx")   ? 256
                      : !strcmp(name, "scalar") ? 64
                                                : 128);
}

/* stream.c: a separate file, because clang makes XXH3_64bits() about twice slower when the
 * streaming functions of XXH3 are used in the same one. */
uint64_t stream_zxh(const uint8_t* p, size_t total, size_t size);
uint64_t stream_xxh3(const uint8_t* p, size_t total, size_t size);
uint64_t stream_zxh128(const uint8_t* p, size_t total, size_t size);
uint64_t stream_xxh128(const uint8_t* p, size_t total, size_t size);

#define NOINLINE __attribute__((noinline))
#define RUNS 21
#define NF 9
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
static NOINLINE uint64_t f_lane128(const void* p, size_t n, uint64_t s) {
    uint64_t h[2];
    lanehash128(p, n, s, h);
    return h[0] ^ h[1];
}
static NOINLINE uint64_t f_zxh(const void* p, size_t n, uint64_t s) { return zxh64(p, n, s); }

/* XXH3 takes its seed up to 240 bytes. Above, a seed would make it derive a new 192-byte secret on
 * every call: the address depends on s instead, so that it waits for the previous hash as the
 * others do. Not enough for short inputs: Apple M3 seems to guess the address and does not wait. */
#define SEEDED 240
static volatile uint64_t nil = 0;
static NOINLINE uint64_t f_xxh3(const void* p, size_t n, uint64_t s) {
    if (n <= SEEDED) return XXH3_64bits_withSeed(p, n, s);
    return XXH3_64bits((const uint8_t*)p + (size_t)(s & nil), n);
}
static NOINLINE uint64_t f_xxh128(const void* p, size_t n, uint64_t s) {
    const XXH128_hash_t h = n <= SEEDED ? XXH3_128bits_withSeed(p, n, s)
                                        : XXH3_128bits((const uint8_t*)p + (size_t)(s & nil), n);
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

/* The functions measured: the 64-bit hashes first, zxhash before the others in each group. */
enum { ZXH64, XXH3 = 3, ZXH128 = 5, XXH3_128 = 7, MEMCPY = 8 };
static const char* names[NF] = {"zxh64",  "rapidhash",   "lanehash", "XXH3-64", "XXH64",
                                "zxh128", "lanehash128", "XXH3-128", "memcpy"};

/* Median speeds for each size of chunk, 0 if not measured. */
typedef struct {
    size_t size;
    double m[NF];
} result;
typedef struct {
    int n;
    result r[22];
} results;

static const char* size_text(size_t size, char* out, size_t room) {
    if (size < 1024)
        snprintf(out, room, "%d B", (int)size);
    else if (size < (1U << 20))
        snprintf(out, room, "%d KB", (int)(size >> 10));
    else
        snprintf(out, room, "%d MB", (int)(size >> 20));
    return out;
}

/* Header of a table: its first column, then functions first to last - 1, after `before`. */
static void header(const char* column, const char* before, int first, int last, int memcpy_too) {
    int t;
    printf("| %-24s |", column);
    for (t = first; t < last; t++) {
        char cell[32];
        snprintf(cell, sizeof cell, "%s%s", before, names[t]);
        printf(" %14s |", cell);
    }
    if (memcpy_too) printf(" %14s |", names[MEMCPY]);
    printf("\n|:-------------------------|");
    for (t = first; t < last + memcpy_too; t++) printf("---------------:|");
    printf("\n");
}

/* One line of a summary: zxhash (function `first`) against each of the others, for chunks of
 * `from` to `to` bytes. Geometric mean of the ratios: each size counts as much, and being twice as
 * fast at one makes up for being twice as slow at another, no more. */
static void summary_row(const char* where, const results* x, size_t from, size_t to, int first,
                        int last) {
    char label[64], a[16], b[16];
    int t, i;
    snprintf(label, sizeof label, "%s, %s to %s", where, size_text(from, a, sizeof a),
             size_text(to, b, sizeof b));
    printf("| %-24s |", label);
    for (t = first + 1; t < last; t++) {
        double sum = 0;
        int n = 0;
        char cell[32] = "-";
        for (i = 0; i < x->n; i++)
            if (x->r[i].size >= from && x->r[i].size <= to && x->r[i].m[t] > 0) {
                sum += log(x->r[i].m[first] / x->r[i].m[t]);
                n++;
            }
        if (n) {
            const double v = 100 * (exp(sum / n) - 1);
            snprintf(cell, sizeof cell, "%+.0f %%", v > -0.5 && v < 0.5 ? 0.0 : v);
        }
        printf(" %14s |", cell);
    }
    printf("\n");
}

/* Short inputs give small numbers: they need more digits. */
static int decimals(double v) { return v < 1 ? 3 : v < 10 ? 2 : 1; }

/* The speeds of functions first to last - 1, the fastest in bold, then memcpy if asked. */
static void speeds(const char* column, const results* x, int first, int last, int memcpy_too) {
    int t, i;
    header(column, "", first, last, memcpy_too);
    for (i = 0; i < x->n; i++) {
        const double* const m = x->r[i].m;
        char cell[32];
        double best = 0;
        for (t = first; t < last; t++)
            if (m[t] > best) best = m[t];
        printf("| %-24s |", size_text(x->r[i].size, cell, sizeof cell));
        for (t = first; t < last; t++) {
            snprintf(cell, sizeof cell, m[t] >= best ? "**%.*f**" : "%.*f", decimals(m[t]), m[t]);
            printf(" %14s |", cell);
        }
        if (memcpy_too) printf(" %14.*f |", decimals(m[MEMCPY]), m[MEMCPY]);
        printf("\n");
    }
}

/* Title of a table of speeds. `level` is that of the cache, 0 for the memory: its real size ends
 * the title. */
static void title(const char* where, int level) {
    printf("\n### Speed, data in %s", where);
    print_level(level ? "; CPU: " : "; machine: ", level);
    if (level == 2) print_level(", L3: ", 3);
    printf(")\n\n");
}

/* Measures take a while and the report comes last: stderr shows that they go on. */
static result* add(results* x, size_t size) {
    result* const r = &x->r[x->n++];
    fputc('.', stderr);
    fflush(stderr);
    r->size = size;
    return r;
}

/* Speed on chunks of `size` bytes taken in turn from a working set of `set`. */
static void measure(results* x, const uint8_t* buf, size_t set, size_t size) {
    /* in the order of names[] */
    static const fn f[NF] = {f_zxh,    f_rapid,   f_lane,   f_xxh3,  f_xxh64,
                             f_zxh128, f_lane128, f_xxh128, f_memcpy};
    double* const m = add(x, size)->m;
    static double g[NF][RUNS];
    static volatile uint64_t sink;
    /* 32 MB or the whole set; below 64 bytes, 512 K calls or the whole cache set */
    const size_t n = set / size, most = set > (32U << 20) ? set : (32U << 20);
    const size_t total = size < 4 ? 2U << 20 : size < 64 ? size << 19 : most;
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
}

/* 512 KB given to the streaming functions in pieces of `size` bytes */
static void measure_stream(results* x, const uint8_t* buf, size_t size) {
    static uint64_t (*const f[4])(const uint8_t*, size_t, size_t) = {stream_zxh, stream_xxh3,
                                                                     stream_zxh128, stream_xxh128};
    static const int column[4] = {ZXH64, XXH3, ZXH128, XXH3_128};
    static double g[4][RUNS];
    static volatile uint64_t sink;
    const size_t total = 512U << 10;
    double* const m = add(x, size)->m;
    int r, t, i;
    for (r = 0; r < RUNS; r++)
        for (t = 0; t < 4; t++) {
            const double t0 = now();
            for (i = 0; i < 32; i++) sink ^= f[t](buf, total, size);
            g[t][r] = 32.0 * (double)total / (now() - t0) / 1e9;
        }
    for (t = 0; t < 4; t++) {
        qsort(g[t], RUNS, sizeof(double), cmp);
        m[column[t]] = g[t][RUNS / 2];
    }
}

/* Streaming speeds of zxhash (function `first`) and of XXH3 (function `xxh`), the only two
 * measured: XXH3 goes next to zxhash. Call it last, it renames a column. */
static void report_stream(results* x, int first, int xxh) {
    int i;
    printf("\n### Speed, streaming 512 KB given in pieces\n\n");
    for (i = 0; i < x->n; i++) x->r[i].m[first + 1] = x->r[i].m[xxh];
    names[first + 1] = names[xxh];
    speeds("piece", x, first, first + 2, 0);
}

/* Summary then speeds of zxhash (function `first`) and of the others up to last - 1. */
static void report(const results* cache, const results* mem, const results* stream, int first,
                   int last) {
    printf("\n### Summary: %s against the others\n\n", names[first]);
    header("data, size of the chunks", "vs ", first + 1, last, 0);
    summary_row("Cache", cache, 1, 64, first, last);
    summary_row("Cache", cache, 128, 2048, first, last);
    summary_row("Cache", cache, 4096, 2U << 20, first, last);
    summary_row("Memory", mem, 4096, 2U << 20, first, last);
    summary_row("Streaming", stream, 64, 1024, first, last);
    summary_row("Streaming", stream, 4096, 65536, first, last);
    title("the cache (2 MB", 2);
    speeds("chunk", cache, first, last, 1);
    title("memory (512 MB", 0);
    speeds("chunk", mem, first, last, 1);
}

int main(void) {
    static results cache, mem, stream;
    const size_t dram = (size_t)512 << 20;
    uint8_t* buf = malloc(dram);
    const char* const cpu = cpu_name();
    size_t i, s;
    sinkbuf = malloc(2U << 20);
    if (!buf || !sinkbuf) return 1;
    memset(sinkbuf, 1, 2U << 20);
    for (i = 0; i < dram; i++) buf[i] = (uint8_t)((i * 2654435761U) >> 13);

    fprintf(stderr, "Measuring ");
    for (s = 1; s <= (2U << 20); s *= 2) measure(&cache, buf, 2U << 20, s);
    for (s = 4096; s <= (2U << 20); s *= 8) measure(&mem, buf, dram, s);
    for (s = 64; s <= 65536; s *= 4) measure_stream(&stream, buf, s);
    fprintf(stderr, "\n\n");

    printf("# zxhash benchmark\n\n%s%s", cpu, *cpu ? ", " : "");
    print_backend(zxh_backend());
    printf(", ");
    print_compiler();
    printf(", against rapidhash %s, lanehash %s, xxHash %d.%d.%d (XXH3 ", BENCH_RAPIDHASH_REV,
           BENCH_LANEHASH_REV, XXH_VERSION_MAJOR, XXH_VERSION_MINOR, XXH_VERSION_RELEASE);
    print_backend(xxh_backend());
    printf(")\n\n");
    printf(
        "- **Summary**: +50 %% means that zxhash is 50 %% faster, -20 %% that it is 20 %% "
        "slower,\n");
    printf("  on average over the sizes of chunk of the line (geometric mean).\n");
    printf(
        "- **Speed**: GB/s, higher is better, the fastest hash in bold. memcpy is a reference.\n");
    printf("  Titles give the size of the data, then of the cache or memory.\n");

    printf("\n## 64-bit hashes\n");
    report(&cache, &mem, &stream, ZXH64, ZXH128);
    report_stream(&stream, ZXH64, XXH3);

    printf("\n## 128-bit hashes\n");
    report(&cache, &mem, &stream, ZXH128, MEMCPY);
    report_stream(&stream, ZXH128, XXH3_128);
    return 0;
}
