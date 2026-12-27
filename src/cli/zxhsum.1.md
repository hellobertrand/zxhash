# zxhsum(1)

## NAME
**zxhsum** - Print or check zxhash checksums

## SYNOPSIS
**zxhsum** [**-H** *N*] [**-s** *N*] [**-j**] [*FILE*]...

**zxhsum** **--files-from** [**-H** *N*] [**-s** *N*] [**-j**] [*NAMES*]...

**zxhsum** **-c** [**-q**] [**-w**] [**--status**] [**--ignore-missing**] [**-j**] [**--color** *MODE*] [*LIST*]...

## DESCRIPTION
**zxhsum** prints the zxhash checksum of each *FILE*, one line per file, or checks files against such lines. With no *FILE*, *NAMES* or *LIST*, or when it is `-`, it reads the standard input.

zxhash is a very fast non-cryptographic checksum. It detects accidents, such as a damaged copy or a failing disk, not attacks: somebody can build a different file with the same checksum. Use **sha256sum**(1) against that.

The AVX-512, AVX2, SSE2 or NEON code is picked for the CPU in use. Checksums are the same on every machine.

## OPTIONS
Short options can be grouped (**-cq**), and options may follow files. `--` ends the options.

**-H**, **--hash** *N*
: Size of the checksum in bits: 32, 64 (default) or 128. Prefer 128 to compare billions of files.

**-s**, **--seed** *N*
: Seed, from 0 (default) to 2^64 - 1, in decimal or in hexadecimal after `0x`. Another seed gives unrelated checksums.

**--files-from**
: Print the checksums of the files named in each *NAMES*, one name per line, see **LISTS OF NAMES**.

**-c**, **--check**
: Read lines printed by **zxhsum** from each *LIST* and check the files they name, relative to the current directory. The size and the seed come from the lines: **-H** and **-s** are refused. Empty lines and those that start with `#` are ignored.

**-j**, **--json**
: Print one JSON object per line, see **JSON OUTPUT**. **-c** does not read that format.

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

Others:

**-V**, **--version**
: Print the version, the architecture and the code picked for this CPU.

**-h**, **--help**
: Print a short help.

## OUTPUT FORMAT
One line per file, in columns. **-c** finds there all it needs:

    ZXH64   s0  db58c89da514b48d  empty
    ZXH128  s42  1e4b940710131c9253ac493a03431f2a  README.md

`ZXH32`, `ZXH64`, `ZXH128`
: The function, hence the size.

`s0`, `s42`
: The seed, in decimal.

The third column is the checksum in hexadecimal, most significant digit first. The low half of zxh128, its last 16 digits, is zxh64. The name of the file comes last, after two spaces.

Before version 1.0 of zxhash, a new version may give other checksums, and **-c** then reports intact files as `FAILED`: make the lists again after such an update.

When a name holds a line break or a backslash, the line starts with a backslash and the name is written with `\n`, `\r` and `\\`, as **sha256sum**(1) does. **-c** writes such names in the same way. On Windows, backslashes are left as they are.

Names are written in UTF-8 on Windows, and as they are elsewhere. **-c** also reads lists that start with a byte order mark or are in UTF-16, as `>` writes them in Windows PowerShell 5.1. That shell damages names that are not ASCII: use `cmd` for those.

## LISTS OF NAMES
**--files-from** reads one name per line, with its spaces and without quotes. Empty lines are ignored, but not those that start with `#`: that is a valid name. A carriage return at the end of a line is dropped, for lists made on Windows, unless a file has that very name.

A line that starts with a backslash and holds another one is an escaped name, as described above: `\a\nb` is the name `a`, a line break, `b`, but `\a` is a plain name. On Windows, all names are plain, as `\\server\share\file`.

A list may start with a byte order mark or be in UTF-16, as those of **-c**. When a file cannot be read, the others are still printed, and the exit status is 1. A list without any name is an error.

## JSON OUTPUT
With **-j**, each file gives one object on its own line (JSON Lines):

    {"file":"empty","function":"ZXH64","seed":"0","checksum":"db58c89da514b48d"}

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
**Print a checksum:**

    zxhsum disk.iso

**Record the checksums of several files, then check them:**

    zxhsum *.iso > sums.txt
    zxhsum -c sums.txt

**Show only the problems:**

    zxhsum -cq sums.txt

**A whole directory, with 128 bits:**

    find photos -type f -exec zxhsum -H 128 {} + > sums.txt

**The same with a list of names, which also works without find:**

    find photos -type f | zxhsum -H 128 --files-from > sums.txt

**Check only the files that are here:**

    zxhsum -c --ignore-missing sums.txt

**In a script:**

    if zxhsum -c --status sums.txt; then echo intact; fi

**The checksum alone, for a script:**

    zxhsum disk.iso | awk '{print $3}'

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
