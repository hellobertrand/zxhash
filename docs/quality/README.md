# Quality results

Run on 2026-12-26 on an AMD EPYC 9B45 (Zen 5, AVX-512) with GCC 15.3. Valid for every commit with
these verification values.

## SMHasher3

[Revision `45f870d`](https://gitlab.com/fwojcik/smhasher3/-/tree/45f870d), all tests but speed, with
`--extra`. Reproduce with `tests/smhasher3/run.sh`.

| Log | Input | Verification value | Passed |
|:---|:---|:---|---:|
| [zxhash-64](smhasher3/zxhash-64.txt) | `zxh64` | `0xBE01DCB7` | 252 / 252 |
| [zxhash-32](smhasher3/zxhash-32.txt) | `zxh32` | `0x5F493F1B` | 252 / 252 |
| [zxhash-128](smhasher3/zxhash-128.txt) | `zxh128` | `0xC3A35EB5` | 252 / 252 |
| [zxhash-128.hi](smhasher3/zxhash-128.hi.txt) | high half of `zxh128` | `0x15F90579` | 252 / 252 |
| [zxhash-64.mid](smhasher3/zxhash-64.mid.txt) | `zxh64`, keys padded to 328 bytes | `0xD81071A9` | 252 / 252 |
| [zxhash-128.mid](smhasher3/zxhash-128.mid.txt) | `zxh128`, keys padded to 328 bytes | `0xB9C1C046` | 252 / 252 |
| [zxhash-64.pad](smhasher3/zxhash-64.pad.txt) | `zxh64`, keys padded to 776 bytes | `0x46EFB6E5` | 252 / 252 |
| [zxhash-128.pad](smhasher3/zxhash-128.pad.txt) | `zxh128`, keys padded to 776 bytes | `0x6A3D3E9B` | 252 / 252 |

Padding sends short keys to the loops for 193 to 640 bytes and for longer inputs.

## rurban/smhasher

[Revision `857c81f`](https://github.com/rurban/smhasher/tree/857c81fb5291a9f2d7e20304f92d7f0b4898ef3e),
`--test=All,BIC`. Reproduce with `tests/smhasher/run.sh`.

| Log | Verification value | Failures |
|:---|:---|---:|
| [zxhash64](smhasher/zxhash64.txt) | `0xBE01DCB7` | 0 |
| [zxhash32](smhasher/zxhash32.txt) | `0x5F493F1B` | 0 |
| [zxhash128](smhasher/zxhash128.txt) | `0xC3A35EB5` | 0 |

Ignore the speeds in these logs: see [BENCHMARKS.md](../BENCHMARKS.md). `Hashmap` is a speed test, run
alone on the idle machine: [hashmap](smhasher/hashmap.txt). It can print FAIL on Arm, which `run.sh`
does not count.
