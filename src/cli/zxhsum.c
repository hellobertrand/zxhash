/* SPDX-License-Identifier: BSD-3-Clause */
/*
 * zxhash - Fast non-cryptographic checksum
 *
 * Copyright (c) Bertrand Lebonnois.
 */

/* zxhsum: prints or checks the checksums of files, in the manner of sha256sum. */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "zxhash_dispatch.h"

#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#endif

/* The release of zxhash that gave its results their present form, written with every checksum.
 * Change it only when the results change: files summed before are then reported as such, and not
 * as corrupted. */
#define RESULTS_VERSION "v0.1"

#define MAX_HEX 32
static uint8_t buffer[1 << 18];

typedef struct {
    int bits; /* 32, 64 or 128 */
    uint64_t seed;
} algo_t;

static void print_help(void) {
    printf(
        "Usage: zxhsum [<options>] [<file>]...\n\n"
        "Prints or checks the zxhash checksums of files. With no file, or when file is -,\n"
        "reads the standard input.\n\n"
        "Options:\n"
        "  -H, --hash N      Hash size in bits: 32, 64 or 128 {64}\n"
        "  -s, --seed N      Seed, decimal or 0x hexadecimal {0}\n"
        "  -c, --check       Read checksums from the files and check them\n"
        "  -q, --quiet       With -c, do not print the files that are intact\n\n"
        "Special Options:\n"
        "  -V, --version     Show version information\n"
        "  -h, --help        Show this help message\n\n"
        "Exit status: 0 if all went well, 1 if a file is corrupted, unreadable or could not\n"
        "be checked, 2 if the command is wrong.\n\n"
        "It detects accidents, not attacks: use sha256sum against those.\n");
}

/* Target architecture shown by -V. */
#if defined(_M_ARM64EC) || defined(__arm64ec__) /* also defines x86_64 macros: first */
#define ARCH "arm64ec"
#elif defined(__x86_64__) || defined(_M_X64)
#define ARCH "x86_64"
#elif defined(__i386__) || defined(_M_IX86)
#define ARCH "x86"
#elif defined(__aarch64__) || defined(_M_ARM64)
#define ARCH "arm64"
#elif defined(__arm__) || defined(_M_ARM)
#define ARCH "arm"
#elif defined(__riscv)
#define ARCH "riscv"
#elif defined(__powerpc64__)
#define ARCH "ppc64"
#elif defined(__powerpc__)
#define ARCH "ppc"
#elif defined(__s390x__)
#define ARCH "s390x"
#elif defined(__loongarch__)
#define ARCH "loongarch"
#elif defined(__mips__)
#define ARCH "mips"
#elif defined(__sparc__)
#define ARCH "sparc"
#else
#define ARCH "unknown"
#endif

static void print_version(void) {
    const uint16_t one = 1;
    printf("zxhsum v%d.%d.%d (build %s %d-bit %s, %s), by Bertrand Lebonnois\n", ZXH_VERSION_MAJOR,
           ZXH_VERSION_MINOR, ZXH_VERSION_PATCH, ARCH, (int)(8 * sizeof(void*)),
           *(const uint8_t*)&one ? "LE" : "BE", zxh_backend_dispatch());
}

static void complain(const char* name, const char* what) {
    fflush(stdout); /* keeps the two outputs in order */
    fprintf(stderr, "zxhsum: %s: %s\n", name, what);
}

/* The checksum of a file in hexadecimal, most significant digit first. Returns 0 on failure,
 * after a message. */
static int sum_file(const char* name, algo_t algo, char hex[MAX_HEX + 1]) {
    const int from_stdin = !strcmp(name, "-");
    FILE* const f = from_stdin ? stdin : fopen(name, "rb");
    zxh_state_t st;
    size_t n;
    int error;
    if (!f) {
        complain(name, strerror(errno));
        return 0;
    }
    zxh_init(&st, algo.seed);
    errno = 0;
    while ((n = fread(buffer, 1, sizeof buffer, f)) > 0) zxh_update_dispatch(&st, buffer, n);
    error = ferror(f) ? (errno ? errno : EIO) : 0;
    if (!from_stdin) fclose(f);
    if (error) {
        complain(name, strerror(error));
        return 0;
    }
    if (algo.bits == 32) {
        snprintf(hex, MAX_HEX + 1, "%08lx", (unsigned long)zxh_digest32(&st));
    } else {
        const zxh128_t h = zxh_digest128(&st); /* its low half is zxh64 */
        if (algo.bits == 128)
            snprintf(hex, MAX_HEX + 1, "%016llx%016llx", (unsigned long long)h.hi,
                     (unsigned long long)h.lo);
        else
            snprintf(hex, MAX_HEX + 1, "%016llx", (unsigned long long)h.lo);
    }
    return 1;
}

/* One line per file, in columns: function, version of the results, seed, checksum, name.
 *   ZXH64   v0.1  s0  db58c89da514b48d  name
 * A name holding a line break or a backslash is escaped and its line starts with a backslash,
 * as sha256sum does. */
static int print_sum(const char* name, algo_t algo) {
    char hex[MAX_HEX + 1];
    const char* c;
#if defined(_WIN32)
    const char* const special = "\n\r"; /* the backslash separates directories */
#else
    const char* const special = "\n\r\\";
#endif
    const int escape = strpbrk(name, special) != NULL;
    if (!sum_file(name, algo, hex)) return 0;
    printf("%sZXH%-3d  %s  s%llu  %s  ", escape ? "\\" : "", algo.bits, RESULTS_VERSION,
           (unsigned long long)algo.seed, hex);
    if (!escape) {
        puts(name);
        return 1;
    }
    for (c = name; *c; c++) {
        if (*c == '\n')
            fputs("\\n", stdout);
        else if (*c == '\r')
            fputs("\\r", stdout);
        else if (*c == '\\')
            fputs("\\\\", stdout);
        else
            putchar(*c);
    }
    putchar('\n');
    return 1;
}

/* The next line without its end, in *line, which grows as needed. Returns 0 at the end. A null
 * byte inside is kept, *len counts it. */
static int read_line(FILE* f, char** line, size_t* cap, size_t* len) {
    size_t n = 0;
    int c;
    while ((c = getc(f)) != EOF && c != '\n') {
        if (n + 1 >= *cap) {
            const size_t more = *cap ? *cap * 2 : 256;
            char* const p = (char*)realloc(*line, more);
            if (!p) {
                fputs("zxhsum: out of memory\n", stderr);
                exit(1);
            }
            *line = p;
            *cap = more;
        }
        (*line)[n++] = (char)c;
    }
    if (c == EOF && !n) return 0;
    if (n && (*line)[n - 1] == '\r') n--; /* a list that went through a Windows editor */
    if (n) (*line)[n] = 0;
    *len = n;
    return 1;
}

static int unescape(char* s) {
    char* out = s;
    for (; *s; s++) {
        if (*s != '\\') {
            *out++ = *s;
            continue;
        }
        s++;
        if (*s == 'n')
            *out++ = '\n';
        else if (*s == 'r')
            *out++ = '\r';
        else if (*s == '\\')
            *out++ = '\\';
        else
            return 0;
    }
    *out = 0;
    return 1;
}

/* A 64-bit number at s; *end is what follows. Returns 0 if there is none or it is too large. */
static int number(const char* s, int base, uint64_t* v, char** end) {
    if (!isxdigit((unsigned char)*s)) return 0; /* strtoull takes spaces and signs */
    errno = 0;
    *v = strtoull(s, end, base);
    return *end != s && !errno;
}

typedef struct {
    algo_t algo;
    int known;             /* 0 if the results are those of another version */
    char hex[MAX_HEX + 1]; /* lower case */
    char* name;
} entry_t;

/* Cuts the column at *p, which spaces must follow, and moves *p to the next one. The name is
 * the last column and starts two spaces after the checksum: its own spaces are kept. */
static char* column(char** p, int is_last_before_name) {
    char* const start = *p;
    char* end = start + strcspn(start, " ");
    if (end == start || !*end) return NULL;
    *end++ = 0;
    if (is_last_before_name) {
        if (*end++ != ' ') return NULL;
    } else {
        end += strspn(end, " ");
    }
    *p = end;
    return start;
}

/* Splits a line of print_sum, in place. The seed and the digits are not looked at when the
 * version is not ours: another one may write them differently. */
static int parse(char* line, size_t len, entry_t* e) {
    const int escaped = line[0] == '\\';
    char *p = line + escaped, *function, *version, *seed, *hex, *end;
    uint64_t v;
    if (strlen(line) != len) return 0;
    if (!(function = column(&p, 0)) || !(version = column(&p, 0)) || !(seed = column(&p, 0)) ||
        !(hex = column(&p, 1)) || !*p)
        return 0;
    e->name = p;
    if (escaped && !unescape(e->name)) return 0;
    if (strncmp(function, "ZXH", 3) || !number(function + 3, 10, &v, &end) || *end) return 0;
    if (v != 32 && v != 64 && v != 128) return 0;
    e->algo.bits = (int)v;
    if (version[0] != 'v' || !isdigit((unsigned char)version[1])) return 0;
    e->known = !strcmp(version, RESULTS_VERSION);
    if (!e->known) return 1;
    if (seed[0] != 's' || !number(seed + 1, 10, &e->algo.seed, &end) || *end) return 0;
    len = strlen(hex);
    if (len != (size_t)e->algo.bits / 4 || strspn(hex, "0123456789abcdefABCDEF") != len) return 0;
    for (p = e->hex; *hex; hex++) *p++ = (char)tolower((unsigned char)*hex);
    *p = 0;
    return 1;
}

typedef struct {
    unsigned long ok, corrupted, unreadable, version, malformed;
} counts_t;

static void check_line(char* line, size_t len, int list_is_stdin, int quiet, counts_t* n) {
    char hex[MAX_HEX + 1];
    entry_t e;
    if (!parse(line, len, &e)) {
        n->malformed++;
    } else if (!e.known) {
        printf("%s: NOT CHECKED, summed by another version of zxhash\n", e.name);
        n->version++;
    } else if (list_is_stdin && !strcmp(e.name, "-")) {
        complain("-", "cannot be both the list and a file to check");
        n->unreadable++;
    } else if (!sum_file(e.name, e.algo, hex)) {
        printf("%s: FAILED to read\n", e.name);
        n->unreadable++;
    } else if (strcmp(hex, e.hex)) {
        printf("%s: FAILED\n", e.name);
        n->corrupted++;
    } else {
        if (!quiet) printf("%s: OK\n", e.name);
        n->ok++;
    }
}

static void warn_count(unsigned long n, const char* what) {
    if (n) fprintf(stderr, "zxhsum: WARNING: %lu %s\n", n, what);
}

static int check_list(const char* name, int quiet) {
    const int from_stdin = !strcmp(name, "-");
    FILE* const f = from_stdin ? stdin : fopen(name, "rb");
    counts_t n = {0, 0, 0, 0, 0};
    char* line = NULL;
    size_t cap = 0, len;
    int error;
    if (!f) {
        complain(name, strerror(errno));
        return 0;
    }
    errno = 0;
    while (read_line(f, &line, &cap, &len))
        if (len) check_line(line, len, from_stdin, quiet, &n);
    error = ferror(f);
    free(line);
    if (!from_stdin) fclose(f);
    if (error) complain(name, "read error");
    fflush(stdout);
    if (!error && !(n.ok + n.corrupted + n.unreadable + n.version)) {
        complain(name, "no zxhsum line found");
        return 0;
    }
    warn_count(n.corrupted, "corrupted file(s)");
    warn_count(n.unreadable, "file(s) could not be read");
    warn_count(n.version, "file(s) summed by another version of zxhash, not checked");
    warn_count(n.malformed, "line(s) not understood");
    return !error && !(n.corrupted + n.unreadable + n.version + n.malformed);
}

static int bad_usage(const char* what, const char* arg) {
    fprintf(stderr, "zxhsum: %s%s\nTry 'zxhsum --help'.\n", what, arg);
    return 2;
}

static const struct {
    char letter;
    const char* name;
    int has_value;
} options[] = {{'H', "hash", 1},  {'s', "seed", 1},    {'c', "check", 0},
               {'q', "quiet", 0}, {'V', "version", 0}, {'h', "help", 0}};
enum { OPTIONS = sizeof options / sizeof *options };

typedef struct {
    algo_t algo;
    int check, quiet, algo_given;
} settings_t;

/* Returns the exit status if the program ends here, else -1. */
static int apply(settings_t* set, char letter, const char* value) {
    char* end;
    uint64_t v;
    switch (letter) {
        case 'H':
            if (!number(value, 10, &v, &end) || *end || (v != 32 && v != 64 && v != 128))
                return bad_usage("the hash size is 32, 64 or 128, not ", value);
            set->algo.bits = (int)v;
            set->algo_given = 1;
            return -1;
        case 's': {
            const int hexa = value[0] == '0' && (value[1] == 'x' || value[1] == 'X');
            if (!number(value + 2 * hexa, hexa ? 16 : 10, &v, &end) || *end)
                return bad_usage("the seed is a number below 2^64, not ", value);
            set->algo.seed = v;
            set->algo_given = 1;
            return -1;
        }
        case 'c':
            set->check = 1;
            return -1;
        case 'q':
            set->quiet = 1;
            return -1;
        case 'V':
            print_version();
            break;
        default:
            print_help();
            break;
    }
    return fflush(stdout) ? 1 : 0;
}

/* Applies the option at argv[*i], or the group of short ones (-cq), and moves *i over the value
 * it takes from the next argument. Returns as apply(). */
static int parse_option(settings_t* set, int argc, char** argv, int* i) {
    const char* p = argv[*i] + 1;
    const int is_long = *p == '-';
    do {
        const size_t n = is_long ? strcspn(++p, "=") : 1;
        const char* value = p + n;
        int k, status;
        for (k = 0; k < OPTIONS; k++)
            if (is_long ? strlen(options[k].name) == n && !strncmp(p, options[k].name, n)
                        : options[k].letter == *p)
                break;
        if (k == OPTIONS) return bad_usage("unknown option ", argv[*i]);
        if (options[k].has_value) {
            if (is_long && *value)
                value++; /* --hash=128 */
            else if (!*value) {
                if (*i + 1 == argc) return bad_usage("a value must follow ", argv[*i]);
                value = argv[++*i];
            }
            return apply(set, options[k].letter, value);
        }
        if (is_long && *value) return bad_usage("no value is allowed in ", argv[*i]);
        status = apply(set, options[k].letter, NULL);
        if (status >= 0) return status;
        p++;
    } while (!is_long && *p);
    return -1;
}

int main(int argc, char** argv) {
    settings_t set = {{64, 0}, 0, 0, 0};
    int files = 0, ended = 0, ok = 1, i;
#if defined(_WIN32)
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY); /* the same lists on every system */
#endif
    for (i = 1; i < argc; i++) { /* options may follow files, which are moved to argv[0..] */
        if (ended || argv[i][0] != '-' || !argv[i][1]) {
            argv[files++] = argv[i];
        } else if (!strcmp(argv[i], "--")) {
            ended = 1;
        } else {
            const int status = parse_option(&set, argc, argv, &i);
            if (status >= 0) return status;
        }
    }
    if (set.check && set.algo_given)
        return bad_usage("-H and -s have no use with -c: the list holds them", "");
    if (set.quiet && !set.check) return bad_usage("-q needs -c", "");

    if (!files) {
        ok = set.check ? check_list("-", set.quiet) : print_sum("-", set.algo);
    } else {
        for (i = 0; i < files; i++)
            if (!(set.check ? check_list(argv[i], set.quiet) : print_sum(argv[i], set.algo)))
                ok = 0;
    }
    if (fflush(stdout) || ferror(stdout)) { /* a full disk must not look like a success */
        fputs("zxhsum: cannot write the output\n", stderr);
        return 1;
    }
    return ok ? 0 : 1;
}
