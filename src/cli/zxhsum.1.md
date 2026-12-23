# zxhsum(1)

## NAME
**zxhsum** - Print or check zxhash checksums

## SYNOPSIS
**zxhsum** [**-H** *N*] [**-s** *N*] [**-j**] [*FILE*]...

**zxhsum** **-c** [**-q**] [**-j**] [**--color** *MODE*] [*LIST*]...

## DESCRIPTION
**zxhsum** prints the zxhash checksum of each *FILE*, one line per file, or checks files against such lines. With no *FILE*, or when it is `-`, it reads the standard input.

zxhash is a very fast non-cryptographic checksum. It detects accidents, such as a damaged copy or a failing disk, not attacks: somebody can build a different file with the same checksum. Use **sha256sum**(1) against that.

The AVX-512, AVX2, SSE2 or NEON code is picked for the CPU in use. Checksums are the same on every machine.

## OPTIONS
Short options can be grouped (**-cq**), and options may follow files. `--` ends the options.

**-H**, **--hash** *N*
: Size of the checksum in bits: 32, 64 (default) or 128. Prefer 128 to compare billions of files.

**-s**, **--seed** *N*
: Seed, from 0 (default) to 2^64 - 1, in decimal or in hexadecimal after `0x`. Another seed gives unrelated checksums.

**-c**, **--check**
: Read lines printed by **zxhsum** from each *LIST* and check the files they name, relative to the current directory. The size and the seed come from the lines: **-H** and **-s** are refused.

**-q**, **--quiet**
: With **-c**, do not print the files that are intact.

**-j**, **--json**
: Print one JSON object per line, see **JSON OUTPUT**. **-c** does not read that format.

**--color** *MODE*
: Color the results of **-c**: `always`, `never` or `auto` (default), that is only on a terminal, and not when `NO_COLOR` is set or `TERM` is `dumb`. Printed checksums and JSON never have colors.

**-V**, **--version**
: Print the version, the architecture and the code picked for this CPU.

**-h**, **--help**
: Print a short help.

## OUTPUT FORMAT
One line per file, in columns. **-c** finds there all it needs:

    ZXH64   v0.1  s0  db58c89da514b48d  empty
    ZXH128  v0.1  s42  1e4b940710131c9253ac493a03431f2a  README.md

`ZXH32`, `ZXH64`, `ZXH128`
: The function, hence the size.

`v0.1`
: The release of zxhash that gave the results their present form. It does not follow every release: it changes only when the results do. **-c** then reports older lines as `NOT CHECKED` instead of corrupted.

`s0`, `s42`
: The seed, in decimal.

The fourth column is the checksum in hexadecimal, most significant digit first. The low half of zxh128, its last 16 digits, is zxh64. The name of the file comes last, after two spaces.

When a name holds a line break or a backslash, the line starts with a backslash and the name is written with `\n`, `\r` and `\\`, as **sha256sum**(1) does. **-c** writes such names in the same way. On Windows, backslashes are left as they are.

Names are written in UTF-8 on Windows, and as they are elsewhere. **-c** also reads lists that start with a byte order mark or are in UTF-16, as `>` writes them in Windows PowerShell 5.1. That shell damages names that are not ASCII: use `cmd` for those.

## JSON OUTPUT
With **-j**, each file gives one object on its own line (JSON Lines):

    {"file":"empty","function":"ZXH64","version":"v0.1","seed":"0","checksum":"db58c89da514b48d"}

The seed is a string, because many programs round numbers above 2^53. With **-c**:

    {"file":"empty","status":"ok"}

The status is `ok`, `corrupted`, `unreadable` or `not_checked`, the last for a file summed by another version of zxhash. Messages still go to the standard error, and the exit status is the same as without **-j**.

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

**The checksum alone, for a script:**

    zxhsum disk.iso | awk '{print $4}'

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
