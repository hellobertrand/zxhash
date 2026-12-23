/* SPDX-License-Identifier: BSD-3-Clause */
/*
 * zxhash - Fast non-cryptographic checksum
 *
 * Copyright (c) Bertrand Lebonnois.
 */

/* zxhsum: prints or checks the checksums of files, in the manner of sha256sum. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "zxhash_dispatch.h"

#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#endif

/* Written with every checksum. Raise it whenever the results of zxhash change, so that files
 * summed before are reported as such and not as corrupted. */
#define RESULTS_VERSION 1

#define MAX_HEX 32
static uint8_t buffer[1 << 18];

static const char usage[] =
    "Usage: zxhsum [-a 32|64|128] [file...]    print checksums\n"
    "       zxhsum -c [-q] [file...]           check the files listed by zxhsum\n"
    "\n"
    "With no file, or when file is -, reads the standard input.\n"
    "\n"
    "  -a, --algo N     zxh32, zxh64 (default) or zxh128\n"
    "  -c, --check      read checksums from the files and check them\n"
    "  -q, --quiet      with -c, do not print the files that are intact\n"
    "  -h, --help       print this help\n"
    "  -V, --version    print the version and the backend in use\n"
    "\n"
    "Exit status: 0 if all went well, 1 if a file is corrupted, unreadable or could not be\n"
    "checked, 2 if the command is wrong.\n"
    "\n"
    "It detects accidents, not attacks: use sha256sum against those.\n";

static void complain(const char* name, const char* what) {
    fflush(stdout); /* keeps the two outputs in order */
    fprintf(stderr, "zxhsum: %s: %s\n", name, what);
}

/* The checksum of a file in hexadecimal, most significant digit first. Returns 0 on failure,
 * after a message. */
static int sum_file(const char* name, int bits, char hex[MAX_HEX + 1]) {
    const int from_stdin = !strcmp(name, "-");
    FILE* const f = from_stdin ? stdin : fopen(name, "rb");
    zxh_state_t st;
    size_t n;
    int error;
    if (!f) {
        complain(name, strerror(errno));
        return 0;
    }
    zxh_init(&st, 0);
    errno = 0;
    while ((n = fread(buffer, 1, sizeof buffer, f)) > 0) zxh_update_dispatch(&st, buffer, n);
    error = ferror(f) ? (errno ? errno : EIO) : 0;
    if (!from_stdin) fclose(f);
    if (error) {
        complain(name, strerror(error));
        return 0;
    }
    if (bits == 32) {
        snprintf(hex, MAX_HEX + 1, "%08lx", (unsigned long)zxh_digest32(&st));
    } else {
        const zxh128_t h = zxh_digest128(&st); /* its low half is zxh64 */
        if (bits == 128)
            snprintf(hex, MAX_HEX + 1, "%016llx%016llx", (unsigned long long)h.hi,
                     (unsigned long long)h.lo);
        else
            snprintf(hex, MAX_HEX + 1, "%016llx", (unsigned long long)h.lo);
    }
    return 1;
}

/* One line per file: "zxh64-v1:<hex>  <name>". A name holding a line break or a backslash is
 * escaped and its line starts with a backslash, as sha256sum does. */
static int print_sum(const char* name, int bits) {
    char hex[MAX_HEX + 1];
    const char* c;
#if defined(_WIN32)
    const char* const special = "\n\r"; /* the backslash separates directories */
#else
    const char* const special = "\n\r\\";
#endif
    if (!sum_file(name, bits, hex)) return 0;
    if (!strpbrk(name, special)) {
        printf("zxh%d-v%d:%s  %s\n", bits, RESULTS_VERSION, hex, name);
        return 1;
    }
    printf("\\zxh%d-v%d:%s  ", bits, RESULTS_VERSION, hex);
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

typedef struct {
    int bits;
    int version;
    char hex[MAX_HEX + 1]; /* lower case */
    char* name;
} entry_t;

/* Splits a line of print_sum, in place. The digits are not looked at when the version is not
 * ours: another one may write them differently. */
static int parse(char* line, size_t len, entry_t* e) {
    const int escaped = line[0] == '\\';
    char *p = line + escaped, *end;
    size_t n;
    long v;
    if (strlen(line) != len) return 0;
    if (strncmp(p, "zxh", 3)) return 0;
    p += 3;
    v = strtol(p, &end, 10);
    if (v != 32 && v != 64 && v != 128) return 0;
    e->bits = (int)v;
    if (strncmp(end, "-v", 2) || end[2] < '1' || end[2] > '9') return 0;
    v = strtol(end + 2, &end, 10);
    if (*end != ':' || v > 1000000) return 0;
    e->version = (int)v;
    p = end + 1;
    e->name = strstr(p, "  ");
    if (!e->name || !e->name[2]) return 0;
    n = (size_t)(e->name - p);
    e->name += 2;
    if (escaped && !unescape(e->name)) return 0;
    if (e->version != RESULTS_VERSION) return 1;
    if (n != (size_t)e->bits / 4 || strspn(p, "0123456789abcdefABCDEF") != n) return 0;
    memcpy(e->hex, p, n);
    e->hex[n] = 0;
    for (p = e->hex; *p; p++)
        if (*p >= 'A' && *p <= 'F') *p = (char)(*p - 'A' + 'a');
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
    } else if (e.version != RESULTS_VERSION) {
        printf("%s: NOT CHECKED, summed by another version of zxhash\n", e.name);
        n->version++;
    } else if (list_is_stdin && !strcmp(e.name, "-")) {
        complain("-", "cannot be both the list and a file to check");
        n->unreadable++;
    } else if (!sum_file(e.name, e.bits, hex)) {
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

int main(int argc, char** argv) {
    int bits = 0, check = 0, quiet = 0, ok = 1, i;
#if defined(_WIN32)
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY); /* the same lists on every system */
#endif
    for (i = 1; i < argc && argv[i][0] == '-' && argv[i][1]; i++) {
        const char* const a = argv[i];
        if (!strcmp(a, "--")) {
            i++;
            break;
        }
        if (!strcmp(a, "-c") || !strcmp(a, "--check")) {
            check = 1;
        } else if (!strcmp(a, "-q") || !strcmp(a, "--quiet")) {
            quiet = 1;
        } else if (!strcmp(a, "-a") || !strcmp(a, "--algo")) {
            const char* const v = i + 1 < argc ? argv[++i] : "";
            bits = !strcmp(v, "32") ? 32 : !strcmp(v, "64") ? 64 : !strcmp(v, "128") ? 128 : 0;
            if (!bits) return bad_usage("-a needs 32, 64 or 128", "");
        } else if (!strcmp(a, "-h") || !strcmp(a, "--help")) {
            fputs(usage, stdout);
            return fflush(stdout) ? 1 : 0;
        } else if (!strcmp(a, "-V") || !strcmp(a, "--version")) {
            printf("zxhsum %d.%d.%d (%s)\n", ZXH_VERSION_MAJOR, ZXH_VERSION_MINOR,
                   ZXH_VERSION_PATCH, zxh_backend_dispatch());
            return fflush(stdout) ? 1 : 0;
        } else {
            return bad_usage("unknown option ", a);
        }
    }
    if (check && bits) return bad_usage("-a has no use with -c: the list names it", "");
    if (quiet && !check) return bad_usage("-q needs -c", "");
    if (!bits) bits = 64;

    if (i == argc) {
        ok = check ? check_list("-", quiet) : print_sum("-", bits);
    } else {
        for (; i < argc; i++)
            if (!(check ? check_list(argv[i], quiet) : print_sum(argv[i], bits))) ok = 0;
    }
    if (fflush(stdout) || ferror(stdout)) { /* a full disk must not look like a success */
        fputs("zxhsum: cannot write the output\n", stderr);
        return 1;
    }
    return ok ? 0 : 1;
}
