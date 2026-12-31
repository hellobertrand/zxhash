# zxhsum(1)

## NAME
**zxhsum** - Print or check zxhash hashes

## SYNOPSIS
**zxhsum** [**-a** *N*] [**-s** *N*] [**--tag** | **-j**] [**-T** *N*] [*FILE*]...

**zxhsum** **--files-from** [**-a** *N*] [**-s** *N*] [**--tag** | **-j**] [**-T** *N*] [*NAMES*]...

**zxhsum** **-c** [**-q**] [**-w**] [**--status**] [**--ignore-missing**] [**-j**] [**--color** *MODE*] [**-T** *N*] [*LIST*]...

**zxhsum** **-b** [**-i** *N*] [**-a** *N*] [**-s** *N*] [**-j**] [*FILE*]...

## DESCRIPTION
**zxhsum** prints the zxhash hash of each *FILE*, one line per file, or checks files against such lines. With no *FILE*, *NAMES* or *LIST*, or when it is `-`, it reads the standard input.

zxhash is a very fast non-cryptographic hash. It detects accidents, such as a damaged copy or a failing disk, not attacks: somebody can build a different file with the same hash. Use **sha256sum**(1) against that.

On x86-64, the AVX-512, AVX2 or SSE2 code is picked for the CPU in use; on 64-bit ARM with Linux, the SVE2 or NEON code; on LoongArch with Linux, the LASX, LSX or scalar code. Elsewhere, the code is chosen when **zxhsum** is built: NEON by default on other 64-bit ARM systems. Hashes are the same on every machine.

## OPTIONS
Short options can be grouped (**-cq**), and options may follow files. `--` ends the options.

**-a**, **--algo** *N*
: Algorithm, by the size of its hash in bits: 32, 64 (default) or 128. Prefer 128 to compare billions of files.

**-s**, **--seed** *N*
: Seed, from 0 (default) to 2^64 - 1, in decimal or in hexadecimal after `0x`. Another seed gives unrelated hashes.

**--files-from**
: Print the hashes of the files named in each *NAMES*, one name per line, see **LISTS OF NAMES**.

**-c**, **--check**
: Read lines printed by **zxhsum** from each *LIST* and check the files they name, relative to the current directory. The size and the seed come from the lines: **-a** and **-s** are refused. Empty lines and those that start with `#` are ignored.

**--tag**
: Print the algorithm too, in the style of BSD, see **OUTPUT FORMAT**.

**-j**, **--json**
: Print one JSON object per line, see **JSON OUTPUT**. **-c** does not read that format.

**-T**, **--threads** *N*
: Number of threads, from 1 (default) to 256, or 0 for one per processor. The output is the same, in the same order. See **THREADS** and, for **-b**, **BENCHMARK**.

These options need **-c**:

**-q**, **--quiet**
: Do not print the files that are intact.

**--status**
: Print neither results nor warnings, even with **-w**: the exit status tells whether all is well. Errors, such as a file that cannot be read, still go to the standard error.

**--ignore-missing**
: Skip the files that do not exist, without a word. A *LIST* whose files are all missing is still an error.

**-w**, **--warn**
: Tell the number of each line that is not understood. Without it, only their count is printed. They give the exit status 1 in both cases.

**--color** *MODE*
: Color the results: `always`, `never` or `auto` (default), that is only on a terminal, and not when `NO_COLOR` is set or `TERM` is `dumb`. JSON never has colors.

Benchmark:

**-b**, **--bench**
: Measure the speed of the hashes on each *FILE*, or on a sample of 100 KB when there is none, see **BENCHMARK**. All the algorithms are measured, or only that of **-a**.

**-i**, **--iterations** *N*
: Number of runs for each algorithm, from 1 to 1000 (default: 3). Needs **-b**.

Others:

**-V**, **--version**
: Print the version, the architecture and the code in use, such as `AVX2` or `NEON`.

**-h**, **--help**
: Print a short help.

## OUTPUT FORMAT
One line per file: the hash, two spaces, the name. A seed that is not 0 comes first, in decimal:

    db58c89da514b48d  empty
    s42  779bd45f6e290826  empty

The hash is in hexadecimal, most significant digit first. It has 8, 16 or 32 digits, which tells the algorithm. The low half of zxh128, its last 16 digits, is zxh64.

With **--tag**:

    ZXH64 (empty) = db58c89da514b48d
    ZXH64_s42 (empty) = 779bd45f6e290826

**-c** reads both, and finds there all it needs. Without **--tag**, nothing tells the lists of **zxhsum** from those of another program with hashes of the same length, such as **xxhsum**(1): **-c** then reports intact files as `FAILED`.

Before version 1.0 of zxhash, a new version may give other hashes, and **-c** then reports intact files as `FAILED`: make the lists again after such an update.

When a name holds a line break or a backslash, the line starts with a backslash and the name is written with `\n`, `\r` and `\\`, as **sha256sum**(1) does. **-c** writes such names in the same way. On Windows, backslashes are left as they are.

Names are written in UTF-8 on Windows, and as they are elsewhere. **-c** also reads lists that start with a byte order mark or are in UTF-16, as `>` writes them in Windows PowerShell 5.1. That shell damages names that are not ASCII: use `cmd` for those.

## LISTS OF NAMES
**--files-from** reads one name per line, with its spaces and without quotes. Empty lines are ignored, but not those that start with `#`: that is a valid name. A carriage return at the end of a line is dropped, for lists made on Windows, unless a file has that very name.

A line that starts with a backslash and holds another one is an escaped name, as described above: `\a\nb` is the name `a`, a line break, `b`, but `\a` is a plain name. On Windows, all names are plain, as `\\server\share\file`.

A list may start with a byte order mark or be in UTF-16, as those of **-c**. When a file cannot be read, the others are still printed, and the exit status is 1. A list without any name is an error.

## JSON OUTPUT
With **-j**, each file gives one object on its own line (JSON Lines):

    {"file":"empty","function":"ZXH64","seed":"0","hash":"db58c89da514b48d"}

The seed is a string, because many programs round numbers above 2^53. With **-c**:

    {"file":"empty","status":"ok"}

The status is `ok`, `corrupted` or `unreadable`. Messages still go to the standard error, and the exit status is the same as without **-j**.

JSON is always UTF-8: in a name that is not, each invalid byte is written as U+FFFD.

## THREADS
With **-T**, several files are hashed at the same time. When threads are left without a file, they read ahead for a large one, except on Windows: its hash cannot be split, but reading takes longer than hashing. The standard input and the names of open files, such as `/dev/fd/3`, are read one at a time.

This helps when the files are in memory or on a fast disk, such as an NVMe one. A hard disk may be slower with several threads, because it moves between the files.

A result is printed as soon as it is known and those of all the files before it are printed. There are fewer threads than *N* where the memory is short or the system does not allow as many, or as many open files (`ulimit -n`). Where **zxhsum** was built without threads, **-T** changes nothing.

## BENCHMARK
With **-b**, each *FILE* is first read into memory, so that the disk does not count: it must fit there. `-` is the standard input. An empty file is an error.

Each run hashes the data again and again for about one second, on one core without **-T**, and the best run is kept. Each hash is the seed of the next one, and **-s** gives the first seed. There is one line per algorithm, with the speed in MB/s (10^6 bytes per second) and in hashes per second:

    Sample: 102400 bytes, best of 3 run(s)
    ZXH64      75879.7 MB/s      741012.9 hashes/s

With **-j**, each line is an object, where `file` is `null` for the sample:

    {"file":null,"size":102400,"function":"ZXH64","seed":"0","backend":"neon","threads":1,"iterations":3,"speed_mbps":75879.721,"hashes_per_second":741012.900}

Small files fit in the cache of the CPU, large ones measure its memory too.

With **-T**, all the threads hash the same data at the same time, each on its own, and the speeds count all they do in the same second. The first line tells how many there are: `Sample: 102400 bytes, 8 threads, best of 3 run(s)`.

## EXIT STATUS
**0**
: Every file was read and, with **-c**, is intact.

**1**
: A file is corrupted, unreadable or could not be checked, a line was not understood, or the output could not be written.

**2**
: The command is wrong.

## EXAMPLES
**Print a hash:**

    zxhsum disk.iso

**Record the hashes of several files, then check them:**

    zxhsum *.iso > sums.txt
    zxhsum -c sums.txt

**Show only the problems:**

    zxhsum -cq sums.txt

**A whole directory, with 128 bits:**

    find photos -type f -exec zxhsum -a 128 {} + > sums.txt

**The same with a list of names, which also works without find:**

    find photos -type f | zxhsum -a 128 --files-from > sums.txt

**Check only the files that are here:**

    zxhsum -c --ignore-missing sums.txt

**Check with all the processors:**

    zxhsum -c -T 0 sums.txt

**In a script:**

    if zxhsum -c --status sums.txt; then echo intact; fi

**The hash alone, for a script:**

    zxhsum disk.iso | awk '{print $1}'

**The files that are not intact, with jq:**

    zxhsum -cqj sums.txt | jq -r .file

**From a pipe:**

    tar cf - photos | zxhsum

**The speed of each algorithm, then that of zxh128 on a file, with 5 runs:**

    zxhsum -b
    zxhsum -b -i 5 -a 128 disk.iso

## BUGS
Report bugs at <https://github.com/hellobertrand/zxhash/issues>.

## AUTHORS
Bertrand Lebonnois

## LICENSE
BSD 3-Clause License.

## SEE ALSO
**sha256sum**(1)
