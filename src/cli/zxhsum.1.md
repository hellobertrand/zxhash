# zxhsum(1)

## NAME
**zxhsum** - Print or check zxhash hashes

## SYNOPSIS
**zxhsum** [**-a** *N*] [**-s** *N*] [**--tag** | **-j**] [*FILE*]...

**zxhsum** **-c** [**-q**] [**-j**] [**--color** *MODE*] [*LIST*]...

## DESCRIPTION
**zxhsum** prints the zxhash hash of each *FILE*, one line per file, or checks files against such lines. With no *FILE*, or when it is `-`, it reads the standard input.

zxhash is a very fast non-cryptographic hash. It detects accidents, such as a damaged copy or a failing disk, not attacks: somebody can build a different file with the same hash. Use **sha256sum**(1) against that.

On x86-64, the AVX-512, AVX2 or SSE2 code is picked for the CPU in use. Elsewhere, the code is chosen when **zxhsum** is built: NEON by default on 64-bit ARM. Hashes are the same on every machine.

## OPTIONS
Short options can be grouped (**-cq**), and options may follow files. `--` ends the options.

**-a**, **--algo** *N*
: Algorithm, by the size of its hash in bits: 32, 64 (default) or 128. Prefer 128 to compare billions of files.

**-s**, **--seed** *N*
: Seed, from 0 (default) to 2^64 - 1, in decimal or in hexadecimal after `0x`. Another seed gives unrelated hashes.

**-c**, **--check**
: Read lines printed by **zxhsum** from each *LIST* and check the files they name, relative to the current directory. The size and the seed come from the lines: **-a** and **-s** are refused.

**-q**, **--quiet**
: With **-c**, do not print the files that are intact.

**--tag**
: Print the algorithm too, in the style of BSD, see **OUTPUT FORMAT**.

**-j**, **--json**
: Print one JSON object per line, see **JSON OUTPUT**. **-c** does not read that format.

**--color** *MODE*
: Color the results of **-c**: `always`, `never` or `auto` (default), that is only on a terminal, and not when `NO_COLOR` is set or `TERM` is `dumb`. Printed hashes and JSON never have colors.

**-V**, **--version**
: Print the version, the architecture and the code in use, such as `avx2` or `neon`.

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

## JSON OUTPUT
With **-j**, each file gives one object on its own line (JSON Lines):

    {"file":"empty","function":"ZXH64","seed":"0","hash":"db58c89da514b48d"}

The seed is a string, because many programs round numbers above 2^53. With **-c**:

    {"file":"empty","status":"ok"}

The status is `ok`, `corrupted` or `unreadable`. Messages still go to the standard error, and the exit status is the same as without **-j**.

JSON is always UTF-8: in a name that is not, each invalid byte is written as U+FFFD.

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

**The hash alone, for a script:**

    zxhsum disk.iso | awk '{print $1}'

**The files that are not intact, with jq:**

    zxhsum -cqj sums.txt | jq -r .file

**From a pipe:**

    tar cf - photos | zxhsum

## BUGS
Report bugs at <https://github.com/hellobertrand/zxhash/issues>.

## AUTHORS
Bertrand Lebonnois

## LICENSE
BSD 3-Clause License.

## SEE ALSO
**sha256sum**(1)
