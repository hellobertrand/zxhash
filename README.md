# ZXHASH - Very Fast Non-Cryptographic Hash

[![Build](https://github.com/hellobertrand/zxhash/actions/workflows/build.yml/badge.svg)](https://github.com/hellobertrand/zxhash/actions/workflows/build.yml)
[![Fuzzing](https://github.com/hellobertrand/zxhash/actions/workflows/fuzzing.yml/badge.svg)](https://github.com/hellobertrand/zxhash/actions/workflows/fuzzing.yml)
[![Code Coverage](https://codecov.io/github/hellobertrand/zxhash/graph/badge.svg?token=EP9QUOUNZE)](https://codecov.io/github/hellobertrand/zxhash)
[![SMHasher3](https://img.shields.io/badge/SMHasher3-252%2F252-brightgreen)](#quality)
[![OpenSSF Scorecard](https://api.scorecard.dev/projects/github.com/hellobertrand/zxhash/badge)](https://scorecard.dev/viewer/?uri=github.com/hellobertrand/zxhash)
[![License](https://img.shields.io/badge/license-BSD--3--Clause-blue)](LICENSE)

zxhash is a very fast non-cryptographic hash, built for bulk data: files, pages, blocks and archives.
With SIMD and data in cache, it leads on most CPUs from 4 KiB. It handles inputs of any size and stays 
competitive on short keys.

```c
#include "zxhash.h"

uint32_t zxh32(const void* p, size_t len, uint64_t seed);
uint64_t zxh64(const void* p, size_t len, uint64_t seed);
zxh128_t zxh128(const void* p, size_t len, uint64_t seed);   /* .lo is zxh64 */
```

- **One C99 header**, no dependency: [`src/lib/zxhash.h`](src/lib/zxhash.h).
- **One-shot or streaming**, with the same results: [docs/API.md](docs/API.md).
- **Same result everywhere**: AVX-512, AVX2, SSE2, SVE2, NEON, RVV, LASX, LSX, WebAssembly SIMD128 and scalar code.
- **Specified**: [docs/SPECIFICATION.md](docs/SPECIFICATION.md). Results may change before 1.0: do
  not store them long term yet.

## Use Cases

- **Compression, storage, backups, databases**: detect damaged data.
- **Copies and transfers**: compare what arrived with the original.
- **Caches and build tools**: tell whether a file changed.
- **Deduplication** of your own data: find candidates with `zxh128`, then compare the bytes.
- **Hash tables** with keys you trust: competitive on short keys.

Use `zxh64` by default, `zxh128` to compare billions of items, `zxh32` to save space.

zxhash is not made to resist attacks: collisions are easy to build on purpose. For untrusted data or
authentication, use SHA-256 or BLAKE3; for passwords, Argon2; for hash tables with untrusted keys,
SipHash.

## Benchmarks

Data already in the CPU cache, one core, median GB/s. The tables are for 512 KiB chunks, the fastest
hash in bold.

64-bit hashes:

<p align="center">
  <a href="docs/images/bench-curves.svg">
    <img src="docs/images/bench-curves.svg" alt="Speed of zxh64, XXH3-64, rapidhash and lanehash from 1 byte to 2 MiB on six CPUs" width="100%">
  </a>
</p>

| Machine | zxh64 | rapidhash | lanehash | XXH3-64 | XXH64 |
|---|---:|---:|---:|---:|---:|
| Apple M3 (NEON) | **78.6** | 57.6 | 29.7 | 44.9 | 16.7 |
| Neoverse V2 (SVE2) | **57.7** | 31.6 | 24.2 | 28.2 | 15.9 |
| EPYC 9B45, Zen 5 (AVX-512) | **126.7** | 40.4 | 111.2 | 97.0 | 23.0 |
| EPYC 7B13, Zen 3 (AVX2) | **80.7** | 24.3 | 70.2 | 55.4 | 10.1 |
| Loongson 3C5000L (LASX) | **25.4** | 12.7 | 12.7 | 15.7 | 8.8 |
| SpacemiT X60 (RVV) | **4.3** | 1.4 | 0.5 | 1.4 | 1.7 |

128-bit hashes:

<p align="center">
  <a href="docs/images/bench-curves-128.svg">
    <img src="docs/images/bench-curves-128.svg" alt="Speed of zxh128, XXH3-128 and lanehash128 from 1 byte to 2 MiB on six CPUs" width="100%">
  </a>
</p>

| Machine | zxh128 | lanehash128 | XXH3-128 |
|---|---:|---:|---:|
| Apple M3 (NEON) | **78.6** | 29.7 | 44.9 |
| Neoverse V2 (SVE2) | **58.0** | 24.2 | 28.1 |
| EPYC 9B45, Zen 5 (AVX-512) | **126.7** | 111.8 | 97.2 |
| EPYC 7B13, Zen 3 (AVX2) | **76.5** | 68.4 | 54.5 |
| Loongson 3C5000L (LASX) | **25.3** | 12.7 | 16.4 |
| SpacemiT X60 (RVV) | **4.3** | 0.5 | 1.4 |

Details: [docs/BENCHMARKS.md](docs/BENCHMARKS.md).

## Install

Copy the header, or use CMake or pkg-config: [docs/INSTALL.md](docs/INSTALL.md).

## Command line

`zxhsum` works like `sha256sum`. It is built and installed with the CMake project:

```bash
zxhsum *.iso > sums.txt     # zxh64; -a 32 or -a 128 for the others, -s for a seed
zxhsum -c sums.txt          # check them
```

On a fast disk, `-T` uses several threads, for many files or a large one. The output is the same:

```bash
zxhsum -T 4 *.iso           # -T 0: one thread per processor
```

Each line holds the hash and the file. `--tag` adds the algorithm:

```text
db58c89da514b48d  file
ZXH64 (file) = db58c89da514b48d
```

`-b` measures the speed on this machine, on a sample or on files:

```bash
zxhsum -b                   # all the algorithms, best of 3 runs
zxhsum -b -i 5 -a 128 file  # zxh128 only, best of 5
zxhsum -b -T 0              # all the processors together
```

Before version 1.0, results may change: make the lists again after an update that changes them.
Every option is in the [man page](src/cli/zxhsum.1.md).

## Quality

- **[SMHasher3](https://gitlab.com/fwojcik/smhasher3)**: 252 / 252 for `zxh32`, `zxh64`, 
  `zxh128`, its high half alone, and `zxh64` and `zxh128` with short keys padded to reach each
  of the two loops. All tests but speed, with `--extra`. Reproduce with `tests/smhasher3/run.sh`.
  Logs, and those of rurban/smhasher: [docs/quality](docs/quality/README.md).

  | SMHasher3 name | Hash | Verification value |
  |:---|:---|:---|
  | `zxhash-32` | `zxh32` | `0xEB1F33D9` |
  | `zxhash-64` | `zxh64` | `0x49B8C42E` |
  | `zxhash-128` | `zxh128` | `0xE2D7C995` |

- **Collisions**: 100, 92 and 96 found for 98 expected, with `zxh64` on 16, 255 and 1024 bytes,
  60 billion hashes each, using [xxHash's tester](docs/quality/README.md#collisions).
- **`make test`** compares every backend with a reference implementation and checks corruption,
  collisions and avalanche.
- **Fuzzing**: SIMD, scalar and streaming results are compared on random inputs, with address and
  undefined-behavior sanitizers, every week and on pull requests that change the code. Run it with
  `make fuzz`.
- **Same results everywhere**: CI runs the tests on Linux, macOS, Windows, WebAssembly, and
  32-bit and big-endian targets.
    
## License & Credits

Copyright (c) Bertrand Lebonnois, [BSD 3-Clause](LICENSE).

Inspired by [lanehash](https://github.com/ccipherx/lanehash) (parallel 32x32->64 lanes,
overlapping last read) and [rapidhash](https://github.com/Nicoshev/rapidhash) (64x64->128
multiply-fold).

The constants are outputs of [splitmix64](https://prng.di.unimi.it/splitmix64.c) by Sebastiano
Vigna (public domain), after [Steele, Lea and Flood, 2014](https://doi.org/10.1145/2714064.2660195).
