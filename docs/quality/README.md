# Quality results

Run on an AMD EPYC 9B45 (Zen 5, AVX-512) with GCC 15.3. The results hold as
long as the hash values do not change; `make test` checks samples of them.

## SMHasher3

[Revision `45f870d`](https://gitlab.com/fwojcik/smhasher3/-/tree/45f870d), all tests but speed, with
`--extra`. Reproduce with `tests/smhasher3/run.sh`.

| Log | Input | Verification value | Passed |
|:---|:---|:---|---:|
| [zxhash-64](smhasher3/zxhash-64.txt) | `zxh64` | `0x49B8C42E` | 252 / 252 |
| [zxhash-32](smhasher3/zxhash-32.txt) | `zxh32` | `0xEB1F33D9` | 252 / 252 |
| [zxhash-128](smhasher3/zxhash-128.txt) | `zxh128` | `0xE2D7C995` | 252 / 252 |
| [zxhash-128.hi](smhasher3/zxhash-128.hi.txt) | high half of `zxh128` | `0xD7072A82` | 252 / 252 |
| [zxhash-64.mid](smhasher3/zxhash-64.mid.txt) | `zxh64`, keys padded to 328 bytes | `0x1944BA54` | 252 / 252 |
| [zxhash-128.mid](smhasher3/zxhash-128.mid.txt) | `zxh128`, keys padded to 328 bytes | `0xE33A3EBD` | 252 / 252 |
| [zxhash-64.pad](smhasher3/zxhash-64.pad.txt) | `zxh64`, keys padded to 776 bytes | `0x16B6C500` | 252 / 252 |
| [zxhash-128.pad](smhasher3/zxhash-128.pad.txt) | `zxh128`, keys padded to 776 bytes | `0x3BE714EF` | 252 / 252 |

Padding sends short keys to the loops for 193 to 640 bytes and for longer inputs.

## rurban/smhasher

[Revision `857c81f`](https://github.com/rurban/smhasher/tree/857c81fb5291a9f2d7e20304f92d7f0b4898ef3e),
`--test=All,BIC`. Reproduce with `tests/smhasher/run.sh`.

| Log | Verification value | Failures |
|:---|:---|---:|
| [zxhash64](smhasher/zxhash64.txt) | `0x49B8C42E` | 0 |
| [zxhash32](smhasher/zxhash32.txt) | `0xEB1F33D9` | 0 |
| [zxhash128](smhasher/zxhash128.txt) | `0xE2D7C995` | 0 |

Ignore the speeds in these logs: see [BENCHMARKS.md](../BENCHMARKS.md). `Hashmap` is a speed test, run
alone on the idle machine: [hashmap](smhasher/hashmap.txt). It can print FAIL on Arm, which `run.sh`
does not count.

## Collisions

xxHash's [collision tester](https://github.com/Cyan4973/xxHash/tree/2ec67caeb18ec15ae60c0853174331089acddfc0/tests/collisions),
with `zxh64` added to its `hashes.h`: 60 billion hashes of 64 bits for each size, one size per code path.

| Log | Input size | Expected | Found |
|:---|---:|---:|---:|
| [zxhash64-16](collisions/zxhash64-16.txt) | 16 bytes | 98 | 100 |
| [zxhash64-255](collisions/zxhash64-255.txt) | 255 bytes | 98 | 92 |
| [zxhash64-1024](collisions/zxhash64-1024.txt) | 1024 bytes | 98 | 96 |

Chance alone gives 78 to 118 in 95 % of runs. Command, with 128 GB of memory:
`./collisionsTest zxh64 --filter --nbh=56G --len=16 --threadlog=4`.
