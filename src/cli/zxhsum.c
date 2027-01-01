/* SPDX-License-Identifier: BSD-3-Clause */
/*
 * zxhash - Fast non-cryptographic hash
 *
 * Copyright (c) Bertrand Lebonnois.
 */

/* zxhsum: prints or checks the hashes of files, in the manner of sha256sum, or measures the speed
 * of the hashes. */

/* Files of 2 GiB and more on 32-bit systems. Before the first include. */
#if !defined(_FILE_OFFSET_BITS)
#define _FILE_OFFSET_BITS 64
#endif
/* On BSD, it would hide _SC_NPROCESSORS_ONLN. */
#if !defined(_WIN32) && !defined(__FreeBSD__) && !defined(__DragonFly__) && \
    !defined(__NetBSD__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L /* lstat(), clock_gettime(), pread() */
#endif
#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE /* _SC_NPROCESSORS_ONLN, which _POSIX_C_SOURCE hides */
#endif
#if defined(_WIN32) && !defined(_WIN32_WINNT)
#define _WIN32_WINNT 0x0600 /* condition variables */
#endif

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "zxhash_dispatch.h"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <fcntl.h>
#include <io.h>
#include <process.h>
#include <windows.h>
#if !defined(ENABLE_VIRTUAL_TERMINAL_PROCESSING)
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#else
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#if defined(ZXHSUM_PTHREAD) /* cmake/zxhashCli.cmake */
#include <fcntl.h>
#include <pthread.h>
#endif
#endif

#define MAX_HEX 32
#define CHUNK ((size_t)1 << 18) /* bytes per read */
static uint8_t buffer[CHUNK];   /* of the main thread */

typedef struct {
    int bits; /* 32, 64 or 128 */
    uint64_t seed;
} algo_t;

static void print_version(void);

static void print_help(void) {
    print_version();
    printf(
        "Print or check file hashes using the very fast non-cryptographic hash ZXHASH\n\n"
        "Usage: zxhsum [<options>] [<file>]...\n\n"
        "With no file, or when file is -, reads the standard input.\n\n"
        "Options:\n"
        "  -a, --algo N          Algorithm, by its size in bits: 32, 64 or 128 {64}\n"
        "  -s, --seed N          Seed, decimal or 0x hexadecimal {0}\n"
        "      --files-from      Read file names from each file, one per line\n"
        "  -c, --check           Read hashes from the files and check them\n"
        "      --tag             Print the algorithm too, in the style of BSD\n"
        "  -j, --json            Print one JSON object per line\n"
        "  -T, --threads N       Threads, 0 for one per processor {1}\n\n"
        "Options for -c:\n"
        "  -q, --quiet           Do not print the files that are intact\n"
        "      --status          Print no result: the exit status tells it\n"
        "      --ignore-missing  Skip the files that do not exist\n"
        "  -w, --warn            Tell which lines are not understood\n"
        "      --color MODE      Color the results: auto, always or never {auto}\n\n"
        "Benchmark:\n"
        "  -b, --bench           Measure the speed on each file, or on a sample of 100 KB\n"
        "                        without any: all the algorithms, or that of -a\n"
        "  -i, --iterations N    Runs of about 1 second, the best is kept {3}\n\n"
        "Special Options:\n"
        "  -V, --version         Show version information\n"
        "  -h, --help            Show this help message\n\n"
        "Exit status: 0 if all went well, 1 if a file is corrupted, unreadable or could not\n"
        "be checked, 2 if the command is wrong.\n\n"
        "It detects accidents, not attacks: use sha256sum against those.\n");
}

/* Colors, for what -c says only: the hashes are read back by -c and never have any. */
#define RED "\033[1;31m"
#define GREEN "\033[1;32m"
#define YELLOW "\033[1;33m"
#define RESET "\033[0m"
typedef enum { COLOR_AUTO, COLOR_ALWAYS, COLOR_NEVER } color_t;
static int color_out, color_err; /* whether stdout and stderr get colors */

/* 1 if fd is a terminal that understands colors. */
static int color_terminal(int fd) {
#if defined(_WIN32)
    const HANDLE h = (HANDLE)_get_osfhandle(fd);
    DWORD mode;
    if (h == INVALID_HANDLE_VALUE || !GetConsoleMode(h, &mode)) return 0;
    return (mode & ENABLE_VIRTUAL_TERMINAL_PROCESSING) ||
           SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
#else
    return isatty(fd);
#endif
}

static void color_init(color_t mode) {
    const char* const no_color = getenv("NO_COLOR");
    const char* const term = getenv("TERM");
    if (mode == COLOR_NEVER) return;
    color_out = color_terminal(1); /* on Windows, prepares the console for "always" too */
    color_err = color_terminal(2);
    if (mode == COLOR_ALWAYS)
        color_out = color_err = 1;
    else if ((no_color && *no_color) || (term && !strcmp(term, "dumb")))
        color_out = color_err = 0;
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
    const char* p;
    printf("ZXHASH CLI v%d.%d.%d (build %s %d-bit %s + ", ZXH_VERSION_MAJOR, ZXH_VERSION_MINOR,
           ZXH_VERSION_PATCH, ARCH, (int)(8 * sizeof(void*)), *(const uint8_t*)&one ? "LE" : "BE");
    for (p = zxh_backend_dispatch(); *p; p++) putchar(toupper((unsigned char)*p));
    printf("), by Bertrand Lebonnois\n");
}

/* A name holding a line break or a backslash is escaped, and its line starts with a backslash, as
 * sha256sum does: no name can pass for a line about another file. */
static int needs_escape(const char* name) {
#if defined(_WIN32)
    return strpbrk(name, "\n\r") != NULL; /* the backslash separates directories */
#else
    return strpbrk(name, "\n\r\\") != NULL;
#endif
}

static void print_name(FILE* out, const char* name) {
    if (!needs_escape(name)) {
        fputs(name, out);
        return;
    }
    for (; *name; name++) {
        if (*name == '\n')
            fputs("\\n", out);
        else if (*name == '\r')
            fputs("\\r", out);
        else if (*name == '\\')
            fputs("\\\\", out);
        else
            putc(*name, out);
    }
}

static int json_out; /* --json */
static int tag_out;  /* --tag */

/* Length of the UTF-8 character at s, 0 if it is not valid. */
static int utf8_length(const unsigned char* s) {
    const int n = *s < 0x80 ? 1 : *s < 0xC2 ? 0 : *s < 0xE0 ? 2 : *s < 0xF0 ? 3 : *s < 0xF5 ? 4 : 0;
    int i;
    for (i = 1; i < n; i++)
        if ((s[i] & 0xC0) != 0x80) return 0;
    if ((*s == 0xE0 && s[1] < 0xA0) || (*s == 0xED && s[1] > 0x9F) || (*s == 0xF0 && s[1] < 0x90) ||
        (*s == 0xF4 && s[1] > 0x8F))
        return 0; /* too long a form, surrogate, or above U+10FFFF */
    return n;
}

/* A name as a JSON string. JSON is UTF-8: each byte that is not becomes U+FFFD. */
static void print_json_name(const char* name) {
    const unsigned char* s = (const unsigned char*)name;
    putchar('"');
    while (*s) {
        const int n = utf8_length(s);
        if (!n)
            fputs("\\ufffd", stdout);
        else if (*s < 0x20)
            printf("\\u%04x", *s);
        else {
            if (*s == '"' || *s == '\\') putchar('\\');
            printf("%.*s", n, (const char*)s);
        }
        s += n ? n : 1;
    }
    putchar('"');
}

/* What -c says of a file. */
typedef struct {
    const char *color, *text, *json;
} status_t;
static const status_t intact = {GREEN, "OK", "ok"};
static const status_t corrupted = {RED, "FAILED", "corrupted"};
static const status_t unreadable = {RED, "FAILED to read", "unreadable"};

static void print_status(const char* name, const status_t* status) {
    if (json_out) {
        fputs("{\"file\":", stdout);
        print_json_name(name);
        printf(",\"status\":\"%s\"}\n", status->json);
        return;
    }
    if (needs_escape(name)) putchar('\\');
    print_name(stdout, name);
    printf(": %s%s%s\n", color_out ? status->color : "", status->text, color_out ? RESET : "");
}

/* line: 0 for the whole file. */
static void complain_line(const char* name, unsigned long line, const char* what) {
    fflush(stdout); /* keeps the two outputs in order */
    fputs("zxhsum: ", stderr);
    if (needs_escape(name)) putc('\\', stderr);
    print_name(stderr, name);
    if (line) fprintf(stderr, ":%lu", line);
    fprintf(stderr, ": %s\n", what);
}

static void complain(const char* name, const char* what) { complain_line(name, 0, what); }

/* realloc() that ends the program when there is no memory left. */
static void* resize(void* p, size_t size) {
    void* const q = realloc(p, size);
    if (!q) {
        fputs("zxhsum: out of memory\n", stderr);
        exit(1);
    }
    return q;
}

/* Names are UTF-8 on Windows too, whatever its code page: lists can move between systems. */
static FILE* open_file(const char* name) {
#if defined(_WIN32)
    const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name, -1, NULL, 0);
    wchar_t* wide;
    FILE* f;
    if (!n) {
        errno = EILSEQ;
        return NULL;
    }
    wide = (wchar_t*)resize(NULL, (size_t)n * sizeof *wide);
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, name, -1, wide, n);
    f = _wfopen(wide, L"rb");
    free(wide);
    return f;
#else
    return fopen(name, "rb");
#endif
}

typedef struct {
    algo_t algo;
    int bits_given, algo_given, files_from, check;
    int bench, iterations; /* 0 iterations: not given */
    int threads;
    int quiet, status, ignore_missing, warn; /* with check only */
    color_t color;
} settings_t;

typedef struct {
    unsigned long long ok, corrupted, unreadable, missing, malformed;
} counts_t;

/* A file to hash, then its result. */
typedef struct {
    char* name;
    algo_t algo;
    char expected[MAX_HEX + 1]; /* by -c */
    char hex[MAX_HEX + 1];      /* most significant digit first */
    int error;                  /* an errno, or 0 */
    int missing;                /* there is no such file */
    int done;
} job_t;

/* Threads (-T): POSIX or Windows ones, or none. One mutex guards all they share. */
#define MAX_THREADS 256
#define MAX_THREADS_TEXT "256"
static int threads = 1; /* with the main one */
#if defined(_WIN32)
#define HAS_THREADS 1
typedef CONDITION_VARIABLE cond_t;
#define COND_INIT CONDITION_VARIABLE_INIT
static SRWLOCK mutex = SRWLOCK_INIT;
static void lock(void) { AcquireSRWLockExclusive(&mutex); }
static void unlock(void) { ReleaseSRWLockExclusive(&mutex); }
static void wait_for(cond_t* c) { SleepConditionVariableSRW(c, &mutex, INFINITE, 0); }
static void wake(cond_t* c) { WakeConditionVariable(c); }
static void wake_all(cond_t* c) { WakeAllConditionVariable(c); }
#elif defined(ZXHSUM_PTHREAD)
#define HAS_THREADS 1
typedef pthread_cond_t cond_t;
#define COND_INIT PTHREAD_COND_INITIALIZER
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static void lock(void) { pthread_mutex_lock(&mutex); }
static void unlock(void) { pthread_mutex_unlock(&mutex); }
static void wait_for(cond_t* c) { pthread_cond_wait(c, &mutex); }
static void wake(cond_t* c) { pthread_cond_signal(c); }
static void wake_all(cond_t* c) { pthread_cond_broadcast(c); }
#else
#define HAS_THREADS 0
#endif

/* Number of processors, 1 if it is not known. */
static int processors(void) {
    long n = 1;
#if defined(_WIN32)
    SYSTEM_INFO info;
    GetSystemInfo(&info);
    n = (long)info.dwNumberOfProcessors;
#elif defined(_SC_NPROCESSORS_ONLN)
    n = sysconf(_SC_NPROCESSORS_ONLN);
#endif
    return n < 1 ? 1 : n > MAX_THREADS ? MAX_THREADS : (int)n;
}

#if HAS_THREADS
/* The jobs, a ring in the order of the output. The main thread adds them and
 * hashes too: sleeping at each small file would be slow. */
#define JOBS 1024
static job_t jobs[JOBS];
static unsigned long long jobs_added, jobs_taken, jobs_printed;
static cond_t work = COND_INIT; /* something to do, or printed */
static int idle;                /* threads, with the main one */
static int main_waits;

#if defined(ZXHSUM_PTHREAD)
/* A hash cannot be split: each stride depends on the previous one. But reading takes longer than
 * hashing, so the idle threads read a large file ahead for the one that hashes it, its owner. One
 * file at a time, in a ring of chunks. Not on Windows, where a file opened as usual serves one read
 * at a time. */
#define SLOTS 32
#define SHARED_MIN (16 * CHUNK) /* bytes left that are worth it */
static struct {
    int busy; /* has an owner */
    int fd;
    uint64_t start;                 /* offset of chunk 0 */
    uint64_t chunks, taken, hashed; /* to read, being or done reading, hashed */
    int readers;                    /* reading now */
} shared;
static struct {
    uint8_t* p; /* CHUNK bytes */
    size_t n;   /* fewer at the end of the file or after an error */
    int error, ready;
} slots[SLOTS];
static cond_t chunk_read = COND_INIT; /* for the owner */

/* Size of a regular file, 0 for the others. */
static uint64_t file_size(FILE* f) {
    struct stat st;
    return !fstat(fileno(f), &st) && S_ISREG(st.st_mode) ? (uint64_t)st.st_size : 0;
}

/* Reads CHUNK bytes at an offset. Returns their number, fewer at the end or after an error. */
static size_t read_at(int fd, uint8_t* p, uint64_t at, int* error) {
    size_t done = 0;
    *error = 0;
    while (done < CHUNK) {
        const ssize_t n = pread(fd, p + done, CHUNK - done, (off_t)(at + done));
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) *error = errno;
        if (n <= 0) break;
        done += (size_t)n;
    }
    return done;
}

/* Reads the next chunk of the shared file. Returns 0 if there is none, or no room. With the mutex,
 * released meanwhile. */
static int read_chunk(void) {
    const uint64_t i = shared.taken;
    const int k = (int)(i % SLOTS);
    int error;
    size_t n;
    if (i == shared.chunks || i - shared.hashed == SLOTS) return 0;
    shared.taken++;
    shared.readers++;
    unlock();
    n = read_at(shared.fd, slots[k].p, shared.start + i * CHUNK, &error);
    lock();
    slots[k].n = n;
    slots[k].error = error;
    slots[k].ready = 1;
    shared.readers--;
    wake(&chunk_read);
    return 1;
}

/* Hashes the whole chunks of a file from *at, which it moves, with the help of the idle threads. If
 * there are none, does nothing. Returns an errno, or 0. */
static int share_file(FILE* f, uint64_t* at, uint64_t size, zxh_state_t* st) {
    int error = 0;
    lock();
    if (!idle || shared.busy) {
        unlock();
        return 0;
    }
    shared.busy = 1;
    shared.fd = fileno(f);
    shared.start = *at;
    shared.taken = shared.hashed = 0;
    shared.chunks = (size - *at) / CHUNK;
    wake_all(&work);
    while (shared.hashed < shared.chunks) {
        const int k = (int)(shared.hashed % SLOTS);
        if (slots[k].ready) {
            unlock();
            zxh_update_dispatch(st, slots[k].p, slots[k].n);
            *at += slots[k].n;
            lock();
            slots[k].ready = 0;
            shared.hashed++;
            error = slots[k].error;
            if (error || slots[k].n < CHUNK) break; /* the file is shorter now */
            if (idle) wake(&work);
        } else if (!read_chunk()) {
            wait_for(&chunk_read);
        }
    }
    shared.chunks = shared.taken; /* nothing more to read */
    while (shared.readers) wait_for(&chunk_read);
    if (shared.hashed < shared.taken) {
        int k;
        for (k = 0; k < SLOTS; k++) slots[k].ready = 0;
    }
    shared.busy = 0;
    unlock();
    if (!error && fseeko(f, (off_t)*at, SEEK_SET)) error = errno;
    return error;
}
#else
static int read_chunk(void) { return 0; }
#endif
#endif

/* Hashes the file of a job. buf: CHUNK bytes. */
static void hash_file(job_t* job, uint8_t* buf) {
    const int from_stdin = !strcmp(job->name, "-");
    FILE* const f = from_stdin ? stdin : open_file(job->name);
    zxh_state_t st;
    size_t n;
#if defined(ZXHSUM_PTHREAD)
    uint64_t at = 0, size = 0;
#endif
    job->error = job->missing = 0;
    if (!f) {
        job->error = errno;
        job->missing = errno == ENOENT;
        return;
    }
#if defined(ZXHSUM_PTHREAD)
    if (threads > 1 && !from_stdin) {
        const off_t start = ftello(f); /* maybe not 0 for /dev/fd/N */
        if (start >= 0) {              /* else not seekable */
            at = (uint64_t)start;
            size = file_size(f);
        }
    }
#endif
    zxh_init(&st, job->algo.seed);
    errno = 0;
    do {
#if defined(ZXHSUM_PTHREAD)
        if (size >= SHARED_MIN && at <= size - SHARED_MIN) { /* helpers may come at any time */
            job->error = share_file(f, &at, size, &st);
            if (job->error) break;
            errno = 0;
        }
#endif
        n = fread(buf, 1, CHUNK, f);
        zxh_update_dispatch(&st, buf, n);
#if defined(ZXHSUM_PTHREAD)
        at += n;
#endif
    } while (n == CHUNK); /* less is the end or an error */
    if (ferror(f)) job->error = errno ? errno : EIO;
    if (!from_stdin) fclose(f);
    if (job->error) return;
    if (job->algo.bits == 32) {
        snprintf(job->hex, sizeof job->hex, "%08lx", (unsigned long)zxh_digest32(&st));
    } else {
        const zxh128_t h = zxh_digest128(&st); /* its low half is zxh64 */
        if (job->algo.bits == 128)
            snprintf(job->hex, sizeof job->hex, "%016llx%016llx", (unsigned long long)h.hi,
                     (unsigned long long)h.lo);
        else
            snprintf(job->hex, sizeof job->hex, "%016llx", (unsigned long long)h.lo);
    }
}

/* One line per file. The seed is left out when it is 0.
 *   s42  651af56240bfc701  name
 *   ZXH64_s42 (name) = 651af56240bfc701 */
static void print_sum(const char* name, algo_t algo, const char* hex) {
    if (json_out) { /* the seed is a string: many readers round numbers above 2^53 */
        fputs("{\"file\":", stdout);
        print_json_name(name);
        printf(",\"function\":\"ZXH%d\",\"seed\":\"%llu\",\"hash\":\"%s\"}\n", algo.bits,
               (unsigned long long)algo.seed, hex);
        return;
    }
    if (needs_escape(name)) putchar('\\');
    if (tag_out) {
        printf("ZXH%d", algo.bits);
        if (algo.seed) printf("_s%llu", (unsigned long long)algo.seed);
        fputs(" (", stdout);
        print_name(stdout, name);
        printf(") = %s\n", hex);
    } else {
        if (algo.seed) printf("s%llu  ", (unsigned long long)algo.seed);
        printf("%s  ", hex);
        print_name(stdout, name);
        putchar('\n');
    }
}

/* Prints and counts the result of a job. */
static void report(const job_t* job, const settings_t* set, counts_t* n) {
    const status_t* result = &intact;
    if (job->missing && set->ignore_missing) {
        n->missing++;
        return;
    }
    if (job->error) {
        complain(job->name, strerror(job->error));
        result = &unreadable;
    } else if (!set->check) {
        print_sum(job->name, job->algo, job->hex);
    } else if (strcmp(job->hex, job->expected)) {
        result = &corrupted;
    }
    if (set->check && !set->status && !(set->quiet && result == &intact))
        print_status(job->name, result);
    if (result == &intact)
        n->ok++;
    else if (result == &corrupted)
        n->corrupted++;
    else
        n->unreadable++;
}

#if HAS_THREADS
static struct {
    settings_t set;
    counts_t n; /* not collected yet */
    int busy;   /* a thread prints */
} output;

/* Prints the results that are ready, in order, unless another thread is at it. With the mutex,
 * released meanwhile. */
static void print_ready(void) {
    job_t* job = &jobs[jobs_printed % JOBS];
    if (output.busy || !job->done) return;
    output.busy = 1;
    do {
        unlock();
        report(job, &output.set, &output.n);
        free(job->name);
        lock();
        job->done = 0;
        job = &jobs[++jobs_printed % JOBS];
    } while (job->done);
    output.busy = 0;
    if (main_waits) wake_all(&work);
}

/* Hashes a file or reads a chunk, or waits until there may be one. With the mutex, released
 * meanwhile. */
static void work_or_wait(uint8_t* buf) {
    if (jobs_taken < jobs_added) {
        job_t* const job = &jobs[jobs_taken++ % JOBS];
        unlock();
        hash_file(job, buf);
        lock();
        job->done = 1;
        print_ready();
    } else if (!read_chunk()) {
        const int is_main = buf == buffer;
        idle++;
        if (is_main) main_waits = 1;
        wait_for(&work);
        if (is_main) main_waits = 0;
        idle--;
    }
}

static void bench_forever(void);

/* buf: NULL for a benchmark. */
static void work_forever(uint8_t* buf) {
    if (!buf) bench_forever();
    lock();
    for (;;) work_or_wait(buf);
}

#if defined(_WIN32)
static unsigned __stdcall worker(void* buf) {
    work_forever((uint8_t*)buf);
    return 0;
}
static int thread_start(uint8_t* buf) {
    const HANDLE h = (HANDLE)_beginthreadex(NULL, 0, worker, buf, 0, NULL);
    return h && CloseHandle(h);
}
#else
static void* worker(void* buf) {
    work_forever((uint8_t*)buf);
    return NULL;
}
static int thread_start(uint8_t* buf) {
    pthread_t t;
    return !pthread_create(&t, NULL, worker, buf) && !pthread_detach(t);
}
#endif
#endif

#if defined(ZXHSUM_PTHREAD)
/* Counts the free descriptors, up to n, less one for a list. */
static int openable(int n) {
    const long limit = sysconf(_SC_OPEN_MAX); /* -1: none */
    int count = -1, fd;
    for (fd = 0; count < n && (limit < 0 || fd < limit); fd++)
        if (fcntl(fd, F_GETFD) < 0) count++;
    return count;
}
#endif

/* Works with n threads, this one included, or fewer if the system or the memory is short. */
static void threads_start(int n, const settings_t* set) {
#if HAS_THREADS
    /* Left to open files. Volatile, or compilers may drop it. */
    void* volatile spare = malloc(16 * CHUNK);
    uint8_t* p = NULL; /* never freed */
    int i;
    output.set = *set;
    if (!spare) return;
#if defined(ZXHSUM_PTHREAD)
    if (!set->bench) {
        n = openable(n);
        if (n > 1) p = (uint8_t*)malloc(SLOTS * CHUNK);
        if (!p) {
            free(spare);
            return;
        }
        for (i = 0; i < SLOTS; i++) slots[i].p = p + (size_t)i * CHUNK;
    }
#endif
    for (i = 1; i < n; i++) {
        p = set->bench ? NULL : (uint8_t*)malloc(CHUNK);
        if ((!p && !set->bench) || !thread_start(p)) {
            free(p);
            break;
        }
    }
    free(spare);
    threads = i;
#else
    (void)n;
    (void)set;
#endif
}

/* Waits until at most max jobs are left to print. With 0, adds the counts to n. */
static void collect(unsigned long long max, counts_t* n) {
#if HAS_THREADS
    lock();
    while (jobs_added - jobs_printed > max) work_or_wait(buffer);
    if (!max) {
        n->ok += output.n.ok;
        n->corrupted += output.n.corrupted;
        n->unreadable += output.n.unreadable;
        n->missing += output.n.missing;
        memset(&output.n, 0, sizeof output.n);
    }
    unlock();
#else
    (void)max;
    (void)n;
#endif
}

#if HAS_THREADS
/* Names of open files, which may share a position: the main thread alone reads them, in order. */
static int is_descriptor(const char* name) {
    return !strcmp(name, "-") || !strcmp(name, "/dev/stdin") || !strncmp(name, "/dev/fd/", 8) ||
           !strncmp(name, "/proc/", 6);
}
#endif

/* Hashes a file, now or in another thread: collect() must follow. expected: NULL without -c. */
static void sum_file(const char* name, algo_t algo, const char* expected, const settings_t* set,
                     counts_t* n) {
    const size_t size = strlen(name) + 1;
    job_t job;
    memset(&job, 0, sizeof job);
    job.name = (char*)resize(NULL, size);
    memcpy(job.name, name, size);
    job.algo = algo;
    if (expected) memcpy(job.expected, expected, strlen(expected) + 1);
#if HAS_THREADS
    if (threads > 1 && !is_descriptor(name)) {
        collect(JOBS - 1, n);
        lock();
        jobs[jobs_added++ % JOBS] = job;
        if (idle) wake(&work);
        unlock();
        return;
    }
#endif
    collect(0, n);
    hash_file(&job, buffer);
    report(&job, set, n);
    free(job.name);
}

/* A list being read, as UTF-8. Windows editors put a byte order mark at the start, and Windows
 * PowerShell writes UTF-16 with ">". */
typedef struct {
    FILE* f;
    const char* name;
    unsigned long line; /* from 1 */
    enum { BYTES, UTF16_LE, UTF16_BE } encoding;
    unsigned char next[4]; /* bytes to return before reading more */
    int pos, count;
    long held; /* UTF-16 unit read too early, or -1 */
} list_t;

static void list_start(list_t* l, FILE* f, const char* name) {
    int c;
    l->f = f;
    l->name = name;
    l->line = 0;
    l->encoding = BYTES;
    l->pos = l->count = 0;
    l->held = -1;
    while (l->count < 3 && (c = getc(f)) != EOF) {
        l->next[l->count++] = (unsigned char)c;
        if (l->count == 2 && l->next[0] + l->next[1] == 0xFF + 0xFE && l->next[0] >= 0xFE) {
            l->encoding = l->next[0] == 0xFF ? UTF16_LE : UTF16_BE;
            l->count = 0;
            return;
        }
    }
    if (l->count == 3 && !memcmp(l->next, "\xEF\xBB\xBF", 3)) l->count = 0;
}

/* The next UTF-16 unit, or -1 at the end. One cut by the end of the file gives half of a surrogate
 * pair, which list_getc() refuses. */
static long list_unit(list_t* l) {
    const long held = l->held;
    int a, b;
    l->held = -1;
    if (held >= 0) return held;
    if ((a = getc(l->f)) == EOF) return -1;
    if ((b = getc(l->f)) == EOF) return 0xD800;
    return l->encoding == UTF16_LE ? a | b << 8 : a << 8 | b;
}

/* getc() for a list. Damaged UTF-16 gives a null byte, which parse() refuses: replacing it could
 * give the name of another file. */
static int list_getc(list_t* l) {
    long c;
    int shift;
    if (l->pos < l->count) return l->next[l->pos++];
    if (l->encoding == BYTES) return getc(l->f);
    if ((c = list_unit(l)) < 0) return EOF;
    if (c < 0x80) return (int)c;
    if (c >= 0xD800 && c < 0xE000) { /* half of a character above U+FFFF */
        const long low = c < 0xDC00 ? list_unit(l) : -1;
        if (low >= 0xDC00 && low < 0xE000) {
            c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
        } else {
            l->held = low;
            return 0; /* the other half is missing */
        }
    }
    shift = c < 0x800 ? 6 : c < 0x10000 ? 12 : 18;
    l->pos = l->count = 0;
    l->next[l->count++] = (unsigned char)((shift == 6    ? 0xC0
                                           : shift == 12 ? 0xE0
                                                         : 0xF0) |
                                          c >> shift);
    while (shift) {
        shift -= 6;
        l->next[l->count++] = (unsigned char)(0x80 | (c >> shift & 0x3F));
    }
    return l->next[l->pos++];
}

/* The next line without its end, in *line, which grows as needed. Returns 0 at the end. A null
 * byte inside is kept, *len counts it. */
static int read_line(list_t* l, char** line, size_t* cap, size_t* len) {
    size_t n = 0;
    int c;
    while ((c = list_getc(l)) != EOF && c != '\n') {
        if (n + 1 >= *cap) {
            *cap = *cap ? *cap * 2 : 256;
            *line = (char*)resize(*line, *cap);
        }
        (*line)[n++] = (char)c;
    }
    if (c == EOF && !n) return 0;
    if (n) (*line)[n] = 0;
    *len = n;
    l->line++;
    return 1;
}

/* Drops the end of a Windows line. Returns the new length. */
static size_t drop_cr(char* line, size_t len) {
    if (len && line[len - 1] == '\r') line[--len] = 0;
    return len;
}

static int unescape(char* s) {
    char* out = s;
    while (*s) {
        char c = *s++;
        if (c == '\\') {
            c = *s++;
            if (c == 'n')
                c = '\n';
            else if (c == 'r')
                c = '\r';
            else if (c != '\\')
                return 0; /* also a backslash at the end */
        }
        *out++ = c;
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
    char hex[MAX_HEX + 1]; /* lower case */
    char* name;
} entry_t;

/* Splits a line of print_sum, in place. The name may hold anything, even ") = ". */
static int parse(char* line, size_t len, entry_t* e) {
    const int escaped = line[0] == '\\';
    char *p = line + escaped, *hex;
    const int tag = p[0] == 'Z' && p[1] == 'X' && p[2] == 'H'; /* strncmp() misleads scan-build */
    uint64_t bits = 0;
    size_t digits;
    if (strlen(line) != len) return 0;
    e->algo.seed = 0;
    if (tag) {
        if (!number(p + 3, 10, &bits, &p) || (bits != 32 && bits != 64 && bits != 128)) return 0;
        if (!strncmp(p, "_s", 2) && !number(p + 2, 10, &e->algo.seed, &p)) return 0;
        if (strncmp(p, " (", 2)) return 0;
        e->name = p + 2;
        if (strlen(e->name) < 4 + bits / 4) return 0;
        hex = line + len - bits / 4;
        if (strncmp(hex - 4, ") = ", 4)) return 0;
        hex[-4] = 0;
    } else {
        if (*p == 's') {
            if (!number(p + 1, 10, &e->algo.seed, &p) || strncmp(p, "  ", 2)) return 0;
            p += 2;
        }
        hex = p;
        p += strcspn(p, " ");
        if (strncmp(p, "  ", 2)) return 0;
        *p = 0;
        e->name = p + 2;
    }
    digits = strlen(hex);
    if (strspn(hex, "0123456789abcdefABCDEF") != digits) return 0;
    if (digits != 8 && digits != 16 && digits != 32) return 0;
    if (!*e->name || (escaped && !unescape(e->name))) return 0;
    e->algo.bits = (int)digits * 4;
    for (p = e->hex; *hex; hex++) *p++ = (char)tolower((unsigned char)*hex);
    *p = 0;
    return 1;
}

/* A line which is not understood. */
static void malformed(const list_t* l, const settings_t* set, counts_t* n) {
    if (!set->check || (set->warn && !set->status)) {
        collect(0, n);
        complain_line(l->name, l->line, "not understood");
    }
    n->malformed++;
}

/* Hashes a file named in a list. expected: NULL without -c. */
static void sum_entry(const list_t* l, const char* name, algo_t algo, const char* expected,
                      const settings_t* set, counts_t* n) {
    if (l->f == stdin && !strcmp(name, "-")) {
        collect(0, n);
        complain("-", "cannot be both the list and a file");
        if (set->check && !set->status) print_status(name, &unreadable);
        n->unreadable++;
    } else {
        sum_file(name, algo, expected, set, n);
    }
}

static void check_line(const list_t* l, char* line, size_t len, const settings_t* set,
                       counts_t* n) {
    entry_t e;
    if (parse(line, len, &e))
        sum_entry(l, e.name, e.algo, e.hex, set, n);
    else
        malformed(l, set, n);
}

/* A line of --files-from. Outside Windows, a name may be escaped, or end with a carriage return:
 * it is kept if that file, or link, exists. */
static void sum_line(const list_t* l, char* line, size_t len, const settings_t* set, counts_t* n) {
    int valid = strlen(line) == len, escaped = 0, windows_end = 1;
#if !defined(_WIN32)
    struct stat st;
    escaped = *line == '\\' && strchr(line + 1, '\\');
    windows_end = escaped || (line[len - 1] == '\r' && lstat(line, &st));
#endif
    if (windows_end) len = drop_cr(line, len);
    if (!len) return;
    if (escaped) valid = valid && unescape(++line);
    if (valid)
        sum_entry(l, line, set->algo, NULL, set, n);
    else
        malformed(l, set, n);
}

static void warn_count(unsigned long long n, const char* what) {
    if (n)
        fprintf(stderr, "zxhsum: %sWARNING:%s %llu %s\n", color_err ? YELLOW : "",
                color_err ? RESET : "", n, what);
}

/* Reads a list of hashes (-c) or of names. */
static int do_list(const char* name, const settings_t* set) {
    const int from_stdin = !strcmp(name, "-");
    FILE* const f = from_stdin ? stdin : open_file(name);
    counts_t n = {0, 0, 0, 0, 0};
    list_t list;
    char* line = NULL;
    size_t cap = 0, len;
    int error;
    if (!f) {
        complain(name, strerror(errno));
        return 0;
    }
    list_start(&list, f, name);
    while (read_line(&list, &line, &cap, &len)) {
        if (set->check) {
            len = drop_cr(line, len);
            if (len && *line != '#') check_line(&list, line, len, set, &n);
        } else if (len) { /* # may start a name */
            sum_line(&list, line, len, set, &n);
        }
    }
    error = ferror(f);
    collect(0, &n);
    free(line);
    if (!from_stdin) fclose(f);
    if (error) complain(name, "read error");
    fflush(stdout);
    if (!set->check) {
        if (!error && !(n.ok + n.unreadable + n.malformed)) complain(name, "no file name found");
        return !error && n.ok && !(n.unreadable + n.malformed);
    }
    if (!error && !(n.ok + n.corrupted + n.unreadable + n.missing)) {
        complain(name, "no zxhsum line found");
        return 0;
    }
    if (!set->status) {
        warn_count(n.corrupted, "corrupted file(s)");
        warn_count(n.unreadable, "file(s) could not be read");
        warn_count(n.malformed, "line(s) not understood");
    }
    if (!error && !(n.ok + n.corrupted + n.unreadable)) complain(name, "all the files are missing");
    return !error && n.ok && !(n.corrupted + n.unreadable + n.malformed);
}

/* Benchmark (-b): the speed of the one-shot functions on data in memory. */
#define BENCH_SAMPLE 102400 /* bytes, as xxhsum */
#define BENCH_ITERATIONS 3
#define BENCH_SECONDS 1.0 /* aim of each run */

static double now(void) {
#if defined(_WIN32)
    LARGE_INTEGER t, frequency;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart / (double)frequency.QuadPart;
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + 1e-9 * (double)t.tv_nsec;
#endif
}

/* Bytes in memory, aligned so that two runs of the program compare. */
typedef struct {
    void* block; /* to free */
    uint8_t* p;
    size_t size, room;
} data_t;

static void data_grow(data_t* d, size_t room) {
    void* const block = resize(NULL, room + 63);
    uint8_t* const p = (uint8_t*)block + (63 & (0 - (uintptr_t)block));
    if (d->size) memcpy(p, d->p, d->size);
    free(d->block);
    d->block = block;
    d->p = p;
    d->room = room;
}

/* Reads a whole file. Returns 0 on failure, after a message. */
static int data_load(data_t* d, const char* name) {
    const int from_stdin = !strcmp(name, "-");
    FILE* const f = from_stdin ? stdin : open_file(name);
    size_t n, wanted;
    int error;
    if (!f) {
        complain(name, strerror(errno));
        return 0;
    }
    errno = 0;
    do { /* the block is full, or there is none yet */
        if (d->room > SIZE_MAX / 4) {
            if (!from_stdin) fclose(f);
            complain(name, "too large");
            return 0;
        }
        data_grow(d, d->room ? 2 * d->room : sizeof buffer);
        wanted = d->room - d->size;
        n = fread(d->p + d->size, 1, wanted, f);
        d->size += n;
    } while (n == wanted); /* less is the end or an error */
    error = ferror(f) ? (errno ? errno : EIO) : 0;
    if (!from_stdin) fclose(f);
    if (error || !d->size) {
        complain(name, error ? strerror(error) : "nothing to measure, it is empty");
        return 0;
    }
    return 1;
}

/* Each hash waits for the previous one, its seed. */
static void bench_hash(const data_t* d, algo_t algo, uint64_t passes) {
    volatile uint64_t sink;
    uint64_t h = algo.seed, i;
    for (i = 0; i < passes; i++) {
        if (algo.bits == 32) {
            h = zxh32_dispatch(d->p, d->size, h);
        } else if (algo.bits == 64) {
            h = zxh64_dispatch(d->p, d->size, h);
        } else {
            const zxh128_t v = zxh128_dispatch(d->p, d->size, h);
            h = v.lo ^ v.hi;
        }
    }
    sink = h;
    (void)sink;
}

/* Hashes per second. *passes: how many to start with, updated for the next run. */
static double bench_run(const data_t* d, algo_t algo, double seconds, uint64_t* passes) {
    for (;;) {
        const double start = now();
        double took;
        bench_hash(d, algo, *passes);
        took = now() - start;
        if (took >= seconds / 2) {
            const double each = took / (double)*passes;
            *passes = (uint64_t)(seconds / each) + 1;
            return 1 / each;
        }
        /* too short to be scaled up precisely at first */
        *passes =
            took < seconds / 100 ? *passes * 16 : (uint64_t)((double)*passes * seconds / took) + 1;
    }
}

#if HAS_THREADS
/* Counts what the threads do in the same BENCH_SECONDS: adding up their speeds gives too much. */
static struct {
    data_t d;
    algo_t algo;
    uint64_t passes; /* between two looks at the clock */
    double start;
    unsigned long long number; /* of the run */
    int left;                  /* threads, without the main one */
    double hashes;             /* of those done */
} team;
static cond_t team_done = COND_INIT;

/* Returns the hashes done, with the part of the last ones before the end. */
static double team_run(void) {
    const double end = team.start + BENCH_SECONDS;
    double from = now(), hashes = 0;
    while (from < end) {
        double to;
        bench_hash(&team.d, team.algo, team.passes);
        to = now();
        hashes += (double)team.passes * (to > end ? (end - from) / (to - from) : 1);
        from = to;
    }
    return hashes;
}

static void bench_forever(void) {
    unsigned long long number = 0;
    lock();
    for (;;) {
        double hashes;
        while (team.number == number) wait_for(&work);
        number = team.number;
        unlock(); /* nothing changes until all are done */
        hashes = team_run();
        lock();
        team.hashes += hashes;
        if (!--team.left) wake(&team_done);
    }
}

/* Hashes per second of all the threads. */
static double bench_threads(const data_t* d, algo_t algo, uint64_t passes) {
    double hashes;
    lock();
    team.d = *d;
    team.algo = algo;
    team.passes = passes;
    team.start = now();
    team.number++;
    team.left = threads - 1;
    team.hashes = 0;
    wake_all(&work);
    unlock();
    hashes = team_run();
    lock();
    while (team.left) wait_for(&team_done);
    hashes += team.hashes;
    unlock();
    return hashes / BENCH_SECONDS;
}
#endif

/* Best speed of an algorithm, on one line. name: NULL for the sample. */
static void bench_algo(const char* name, const data_t* d, algo_t algo, int iterations) {
    const int progress = !json_out && color_terminal(2);
    uint64_t passes = 1;
    double best = 0, speed = 0; /* hashes per second, MB/s */
    int i;
#if HAS_THREADS
    if (threads > 1) bench_run(d, algo, BENCH_SECONDS / 100, &passes);
#endif
    for (i = 1; i <= iterations; i++) {
        double rate;
        if (progress) {
            fprintf(stderr, "\rZXH%-3d  run %d/%d", algo.bits, i, iterations);
            if (i > 1) fprintf(stderr, "  %10.1f MB/s", speed);
            fflush(stderr);
        }
#if HAS_THREADS
        if (threads > 1)
            rate = bench_threads(d, algo, passes);
        else
#endif
            rate = bench_run(d, algo, BENCH_SECONDS, &passes);
        if (rate > best) best = rate;
        speed = (double)d->size * best / 1e6;
    }
    if (progress) {
        fprintf(stderr, "\r%50s\r", "");
        fflush(stderr);
    }
    if (json_out) {
        fputs("{\"file\":", stdout);
        if (name)
            print_json_name(name);
        else
            fputs("null", stdout);
        printf(
            ",\"size\":%llu,\"function\":\"ZXH%d\",\"seed\":\"%llu\",\"backend\":\"%s\","
            "\"threads\":%d,\"iterations\":%d,\"speed_mbps\":%.3f,\"hashes_per_second\":%.3f}\n",
            (unsigned long long)d->size, algo.bits, (unsigned long long)algo.seed,
            zxh_backend_dispatch(), threads, iterations, speed, best);
    } else {
        printf("ZXH%-3d  %10.1f MB/s  %12.1f hashes/s\n", algo.bits, speed, best);
    }
    fflush(stdout); /* the next one takes a while */
}

/* name: NULL for the sample. */
static int do_bench(const char* name, const settings_t* set) {
    const int iterations = set->iterations ? set->iterations : BENCH_ITERATIONS;
    data_t d = {NULL, NULL, 0, 0};
    algo_t algo = set->algo;
    int ok = 1;
    if (name) {
        ok = data_load(&d, name);
    } else {
        data_grow(&d, BENCH_SAMPLE);
        for (; d.size < BENCH_SAMPLE; d.size++)
            d.p[d.size] = (uint8_t)(((uint32_t)d.size * 2654435761U) >> 13);
    }
    if (ok) {
        if (!json_out) {
            if (name && needs_escape(name)) putchar('\\');
            print_name(stdout, name ? name : "Sample");
            printf(": %llu bytes, ", (unsigned long long)d.size);
            if (threads > 1) printf("%d threads, ", threads);
            printf("best of %d run(s)\n", iterations);
            fflush(stdout);
        }
        if (set->bits_given)
            bench_algo(name, &d, algo, iterations);
        else
            for (algo.bits = 32; algo.bits <= 128; algo.bits *= 2)
                bench_algo(name, &d, algo, iterations);
    }
    free(d.block);
    return ok;
}

static int bad_usage(const char* what, const char* arg) {
    fprintf(stderr, "zxhsum: %s%s\nTry 'zxhsum --help'.\n", what, arg);
    return 2;
}

/* Options without a letter. */
enum { COLOR = 256, TAG, FILES_FROM, STATUS, IGNORE_MISSING };

static const struct {
    int letter;
    const char* name;
    int has_value;
} options[] = {{'a', "algo", 1},       {'s', "seed", 1},      {FILES_FROM, "files-from", 0},
               {'c', "check", 0},      {TAG, "tag", 0},       {'j', "json", 0},
               {'q', "quiet", 0},      {STATUS, "status", 0}, {IGNORE_MISSING, "ignore-missing", 0},
               {'w', "warn", 0},       {COLOR, "color", 1},   {'b', "bench", 0},
               {'i', "iterations", 1}, {'T', "threads", 1},   {'V', "version", 0},
               {'h', "help", 0}};
enum { OPTIONS = sizeof options / sizeof *options };

/* Returns the exit status if the program ends here, else -1. */
static int apply(settings_t* set, int letter, const char* value) {
    char* end;
    uint64_t v;
    switch (letter) {
        case 'a':
            if (!number(value, 10, &v, &end) || *end || (v != 32 && v != 64 && v != 128))
                return bad_usage("the algorithm is 32, 64 or 128, not ", value);
            set->algo.bits = (int)v;
            set->bits_given = set->algo_given = 1;
            return -1;
        case 's': {
            const int hexa = value[0] == '0' && (value[1] == 'x' || value[1] == 'X');
            if (!number(value, hexa ? 16 : 10, &v, &end) || *end)
                return bad_usage("the seed is a number below 2^64, not ", value);
            set->algo.seed = v;
            set->algo_given = 1;
            return -1;
        }
        case 'b':
            set->bench = 1;
            return -1;
        case 'i':
            if (!number(value, 10, &v, &end) || *end || !v || v > 1000)
                return bad_usage("the number of iterations is from 1 to 1000, not ", value);
            set->iterations = (int)v;
            return -1;
        case 'T':
            if (!number(value, 10, &v, &end) || *end || v > MAX_THREADS)
                return bad_usage("the number of threads is from 0 to " MAX_THREADS_TEXT ", not ",
                                 value);
            set->threads = v ? (int)v : processors();
            return -1;
        case 'c':
            set->check = 1;
            return -1;
        case 'q':
            set->quiet = 1;
            return -1;
        case 'w':
            set->warn = 1;
            return -1;
        case 'j':
            json_out = 1;
            return -1;
        case TAG:
            tag_out = 1;
            return -1;
        case FILES_FROM:
            set->files_from = 1;
            return -1;
        case STATUS:
            set->status = 1;
            return -1;
        case IGNORE_MISSING:
            set->ignore_missing = 1;
            return -1;
        case COLOR:
            if (!strcmp(value, "auto"))
                set->color = COLOR_AUTO;
            else if (!strcmp(value, "always"))
                set->color = COLOR_ALWAYS;
            else if (!strcmp(value, "never"))
                set->color = COLOR_NEVER;
            else
                return bad_usage("the color mode is auto, always or never, not ", value);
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
                value++; /* --algo=128 */
            else if (!*value) {
                if (*i + 1 == argc) return bad_usage("a value must follow ", argv[*i]);
                value = argv[++*i];
            }
            return apply(set, options[k].letter, value);
        }
        if (is_long && *value) return bad_usage("no value is allowed in ", argv[*i]);
        status = apply(set, options[k].letter, "");
        if (status >= 0) return status;
        p++;
    } while (!is_long && *p);
    return -1;
}

/* n: counts the files hashed directly. */
static int do_argument(const char* name, const settings_t* set, counts_t* n) {
    if (set->bench) return do_bench(name, set);
    if (set->check || set->files_from) return do_list(name, set);
    sum_file(name, set->algo, NULL, set, n);
    return 1;
}

static int run(int argc, char** argv) {
    settings_t set = {{64, 0}, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, COLOR_AUTO};
    counts_t n = {0, 0, 0, 0, 0};
    const char* alone;
    int files = 0, ended = 0, ok = 1, i;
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
    if (set.bench && (set.check || set.files_from || tag_out))
        return bad_usage("-b has no use with -c, --files-from or --tag", "");
    if (set.iterations && !set.bench) return bad_usage("-i needs -b", "");
    if (set.check && set.algo_given)
        return bad_usage("-a and -s have no use with -c: the list holds them", "");
    if (set.check && set.files_from) return bad_usage("--files-from has no use with -c", "");
    if (tag_out && (set.check || json_out)) return bad_usage("--tag has no use with -c or -j", "");
    alone = set.quiet            ? "-q"
            : set.warn           ? "-w"
            : set.status         ? "--status"
            : set.ignore_missing ? "--ignore-missing"
                                 : NULL;
    if (alone && !set.check) return bad_usage(alone, " needs -c");
    if (set.check) color_init(set.color);

    if (set.threads > 1) threads_start(set.threads, &set);

    if (set.bench && !json_out) print_version();
    if (!files) {
        ok = do_argument(set.bench ? NULL : "-", &set, &n); /* a benchmark has its own sample */
    } else {
        for (i = 0; i < files; i++)
            if (!do_argument(argv[i], &set, &n)) ok = 0;
    }
    collect(0, &n);
    if (n.unreadable) ok = 0;
    if (fflush(stdout) || ferror(stdout)) { /* a full disk must not look like a success */
        fputs("zxhsum: cannot write the output\n", stderr);
        return 1;
    }
    return ok ? 0 : 1;
}

#if defined(_WIN32)
/* The shell leaves wildcards to the program: the C runtime expands them, with this variable for
 * MinGW and wsetargv.obj for MSVC (cmake/zxhashCli.cmake). */
#if defined(__MINGW32__)
extern int _dowildcard;
int _dowildcard = -1;
#endif

int wmain(int argc, wchar_t** wide) {
    char** const argv = (char**)resize(NULL, ((size_t)argc + 1) * sizeof *argv);
    int i;
    for (i = 0; i < argc; i++) {
        const int n = WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, NULL, 0, NULL, NULL);
        argv[i] = (char*)resize(NULL, (size_t)n + 1);
        argv[i][0] = 0;
        WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, argv[i], n, NULL, NULL);
    }
    argv[argc] = NULL;
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY); /* the same lists on every system */
    return run(argc, argv);
}
#else
int main(int argc, char** argv) { return run(argc, argv); }
#endif
